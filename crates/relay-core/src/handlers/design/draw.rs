//! `design.draw` and `design.read`: a design written and read as markup
//! (`relay_bus::design::markup`), in place of a list of JSON edits and the nodes as stored.
//!
//! A draw is a `design.apply` of the edits its markup stands for: one set of rules, one undo
//! step, one event. What this file adds is what an edit list made its writer do by hand: an id
//! for every tag that gives none, room on the page for a screen that names no place, and a new
//! design when none is named.
//!
//! A draw is staged (`Engine::register_staged`): its markup is read, its parts placed and its
//! ids gathered with the store free, against the parts the design kept then; with the store
//! taken, it is placed again only when those parts changed in between.

use super::apply::apply;
use super::get::{get, named_page, resolve_page};
use super::{create, kind_of, live_design};
use crate::engine::{Ctx, Engine, IntoBus, Unlocked};
use crate::handlers::notes::assert_actor_project;
use relay_bus::design::markup::{self, El, Part};
use relay_bus::design::{explain, parts, NodeKind, NodeOp};
use relay_bus::error::BusError;
use relay_bus::ops::design::{ApplyIn, Draw, DrawIn, DrawOut, GetIn, Read, ReadIn, ReadOut, Reply};
use rusqlite::{params, OptionalExtension};
use serde::Deserialize;
use serde_json::{json, Value};
use std::cell::RefCell;
use std::collections::{BTreeMap, HashSet};
use std::sync::OnceLock;

/// A refusal of edit `ops[i]` told by the line its tag was written on.
fn lined(mut error: BusError, lines: &[u32]) -> BusError {
    let at = error.details.as_ref().and_then(|details| details["index"].as_u64()).map(|at| at as usize);
    if let Some((at, line)) = at.and_then(|at| Some((at, lines.get(at)?))) {
        let told = format!("ops[{at}]");
        if let Some(rest) = error.message.strip_prefix(&told) {
            error.message = format!("line {line}:{rest}");
        }
        if let Some(details) = error.details.as_mut() {
            details["line"] = json!(line);
        }
    }
    error
}

/// Every id the markup gives, so none made up for a tag without one takes it. Walked with a
/// list, not a call a level, each tag read once.
fn given(els: &[El]) -> HashSet<String> {
    let (mut ids, mut left): (HashSet<String>, Vec<&El>) = (HashSet::new(), els.iter().collect());
    while let Some(el) = left.pop() {
        ids.extend(el.attrs.iter().filter(|(key, _)| key == "id" || key == "as").map(|(_, id)| id.clone()));
        left.extend(el.parts.iter().filter_map(|part| match part {
            Part::El(el) => Some(el),
            Part::Text(_) => None,
        }));
    }
    ids
}

/// A draw's markup worked out before the store is taken: read, its parts placed as `seen` has
/// them, and the ids it gives; `seen` is `None` when the design's parts could not be read.
struct Staged {
    warnings: Vec<String>,
    seen: Option<BTreeMap<String, String>>,
    placed: Result<parts::Placed, String>,
    taken: HashSet<String>,
}

/// `markup` read and its parts placed, `kept` the parts its design keeps.
fn stage(markup: &str, kept: Option<BTreeMap<String, String>>) -> Staged {
    let read = markup::read(markup, false);
    let Some(seen) = kept else { return Staged { warnings: read.warnings, seen: None, placed: Err(String::new()), taken: HashSet::new() } };
    let placed = parts::place(read.els, &|name| seen.get(name).or_else(|| ready().get(name)).cloned());
    let taken = placed.as_ref().map(|placed| given(&placed.els)).unwrap_or_default();
    Staged { warnings: read.warnings, seen: Some(seen), placed, taken }
}

/// The read half of a draw, with the store free but for the one read of the parts kept.
fn prepare(ctx: &mut Unlocked, p: &DrawIn) -> Result<Staged, BusError> {
    // A design not there, or not this caller's, is said as before, inside: its parts go unread.
    let kept = match p.design_id {
        Some(id) => ctx.read(|conn| kept(conn, id).bus()).ok(),
        None => Some(BTreeMap::new()),
    };
    Ok(stage(&p.markup, kept))
}

/// The parts a design keeps, each name with its `<part>` as written.
fn kept(conn: &rusqlite::Connection, design: i64) -> rusqlite::Result<BTreeMap<String, String>> {
    let stored: String = conn.prepare_cached("SELECT parts FROM designs WHERE id = ?1")?.query_row([design], |r| r.get(0))?;
    Ok(serde_json::from_str(&stored).unwrap_or_default())
}

/// The ready parts: what the Design plugin's `parts/` name, placed in any design with no `<part>`
/// of its own: Relay's window, sidebar, chat and panel (`relay.markup`; V5.md, step 7), and what
/// nearly every screen of an app has (`screens.markup`). A
/// part the design keeps under the same name comes first.
pub(crate) fn ready() -> &'static BTreeMap<String, String> {
    static READY: OnceLock<BTreeMap<String, String>> = OnceLock::new();
    READY.get_or_init(|| {
        let Some(plugin) = crate::plugins::get("design") else { return BTreeMap::new() };
        ["parts/relay.markup", "parts/screens.markup"].into_iter().filter_map(|set| plugin.file(set))
            .filter_map(|set| parts::place(markup::read(set, false).els, &|_| None).ok())
            .flat_map(|placed| placed.named).filter_map(|(name, part)| Some((name, part?))).collect()
    })
}

pub(super) fn register(e: &mut Engine) {
    e.register_staged::<Draw, Staged>(prepare, |ctx: &mut Ctx, p, staged| {
        let made = p.design_id.is_none();
        // An agent that names neither draws a new design in the project it works in.
        let design = match (p.design_id, p.project_id.or(crate::handlers::notes::actor_project(ctx)?)) {
            (Some(id), _) => live_design(ctx.tx(), id)?,
            (None, Some(project)) => create(ctx, project, p.title.as_deref(), None)?.0,
            (None, None) => return Err(BusError::invalid("design.draw", "give the design_id to draw on, or the project_id a new design is made in")),
        };
        assert_actor_project(ctx, design.project_id)?;
        // The parts it names are taken out and kept, and the uses of a part, one named here or
        // one the design keeps, become the part's own markup: placed again when those changed
        // since they were read.
        let mut parts = kept(ctx.tx(), design.id).bus()?;
        let Staged { warnings, placed, taken, .. } = match staged {
            staged if staged.seen.as_ref() == Some(&parts) => staged,
            _ => stage(&p.markup, Some(parts.clone())),
        };
        let placed = placed.map_err(|why| BusError::invalid("design.markup", why))?;
        let named: Vec<String> = placed.named.iter().map(|(name, _)| name.clone()).collect();
        for (name, part) in placed.named {
            match part {
                Some(part) => drop(parts.insert(name, part)),
                None => drop(parts.remove(&name)),
            }
        }
        let size: usize = parts.iter().map(|(name, part)| name.len() + part.len()).sum();
        if parts.len() > parts::MAX_PARTS || size > parts::MAX_BYTES {
            return Err(BusError::invalid("design.too_large", format!(
                "a design keeps at most {} parts and {} KiB of them; this would make {} and {} KiB. Take one away with <part name=…/>",
                parts::MAX_PARTS, parts::MAX_BYTES / 1024, parts.len(), size.div_ceil(1024),
            )));
        }
        if !named.is_empty() {
            let stored = serde_json::to_string(&parts).map_err(|why| BusError::internal(format!("design {}: its parts do not write: {why}", design.id)))?;
            ctx.tx().prepare_cached("UPDATE designs SET parts = ?2 WHERE id = ?1").bus()?.execute(params![design.id, stored]).bus()?;
        }
        let read = markup::Read { els: placed.els, warnings: warnings.into_iter().chain(placed.warnings).collect() };
        if read.els.is_empty() && !named.is_empty() {
            // Parts alone: kept for the markup that will place them, with nothing drawn yet.
            let rev: i64 = ctx.tx().prepare_cached("SELECT rev FROM designs WHERE id = ?1").bus()?.query_row([design.id], |r| r.get(0)).bus()?;
            return Ok(DrawOut { design_id: design.id, rev, prev_rev: rev, ids: Vec::new(), added: 0, changed: 0, audit_id: None, parts: named, warnings: read.warnings });
        }
        let (page, next_node, mut edits) = {
            let tx = ctx.tx();
            let pages: Vec<(String, Option<String>)> = tx.prepare_cached("SELECT node_id, body FROM design_nodes WHERE design_id = ?1 AND kind = 'page' ORDER BY ord").bus()?
                .query_map([design.id], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?))).bus()?
                .filter_map(Result::ok).filter_map(|(id, body)| named_page(&id, &body)).collect();
            let page = match p.page.as_deref() {
                Some(wanted) => resolve_page(&pages, wanted)?,
                None => pages.first().map(|(id, _)| id.clone()).ok_or_else(|| BusError::not_found("design.page_not_found", format!("design {} has no pages", design.id)))?,
            };
            let failed = RefCell::new(None);
            let kind = |id: &str| -> Option<NodeKind> {
                let found = tx.prepare_cached("SELECT kind FROM design_nodes WHERE design_id = ?1 AND node_id = ?2")
                    .and_then(|mut stmt| stmt.query_row(params![design.id, id], |r| r.get::<_, String>(0)).optional());
                match found {
                    Ok(found) => found.as_deref().and_then(kind_of),
                    Err(why) => {
                        failed.borrow_mut().get_or_insert(why);
                        None
                    }
                }
            };
            let mut taken = taken;
            let mut next: i64 = tx.prepare_cached("SELECT next_node FROM designs WHERE id = ?1").bus()?.query_row([design.id], |r| r.get(0)).bus()?;
            let mut fresh = |made: NodeKind| loop {
                let id = format!("{}-{next}", made.name());
                next += 1;
                if kind(&id).is_none() && taken.insert(id.clone()) {
                    return id;
                }
            };
            let edits = markup::edits(&read.els, &page, &kind, &mut fresh).map_err(|why| BusError::invalid("design.markup", why))?;
            if let Some(why) = failed.into_inner() {
                return Err(why).bus();
            }
            (page, next, edits)
        };
        if edits.ops.is_empty() {
            return Err(BusError::invalid("design.markup", "the markup draws nothing: it holds no tag. Write one tag per node, such as <frame id=home w=390 h=844 fill=#fff></frame>"));
        }
        // A screen that names no place goes beside what the page holds, and the next beside it.
        if !edits.unplaced.is_empty() {
            let on_page: Vec<(f64, f64, f64)> = ctx.tx().prepare_cached("SELECT body FROM design_nodes WHERE design_id = ?1 AND parent_id = ?2 AND kind = 'frame'").bus()?
                .query_map(params![design.id, page], |r| r.get::<_, String>(0)).bus()?
                .filter_map(Result::ok).filter_map(|body| serde_json::from_str::<Value>(&body).ok())
                .map(|node| {
                    let side = |field: &str| node[field].as_f64().unwrap_or(0.);
                    (side("x"), side("y"), side("w"))
                }).collect();
            markup::beside(&mut edits, on_page);
        }
        let mut ops = Vec::with_capacity(edits.ops.len());
        for (at, edit) in edits.ops.iter().enumerate() {
            ops.push(NodeOp::deserialize(edit).map_err(|_| {
                let unread = explain(at, edit);
                lined(BusError::invalid("design.node_invalid", unread.message.clone()).with_details(unread.details()), &edits.lines)
            })?);
        }
        let count = |op: &str| edits.ops.iter().filter(|edit| edit["op"] == op).count() as u32;
        let (added, changed) = (count("add"), count("update"));
        ctx.tx().prepare_cached("UPDATE designs SET next_node = ?2 WHERE id = ?1").bus()?.execute(params![design.id, next_node]).bus()?;
        let applied = apply(ctx, ApplyIn { design_id: design.id, ops, base_rev: p.base_rev, lenient: None, reply: Some(Reply::Short), expect: None })
            .map_err(|error| lined(error, &edits.lines))?;
        if made {
            // Taking back the drawing of a design this call made takes the design with it.
            ctx.set_undo("design.delete", json!({"design_id": design.id}), None);
        }
        let mut warnings = read.warnings;
        warnings.extend(edits.warnings);
        warnings.extend(applied.warnings);
        Ok(DrawOut { design_id: design.id, rev: applied.rev, prev_rev: applied.prev_rev, ids: edits.outer, added, changed, audit_id: applied.audit_id, parts: named, warnings })
    });
    e.register_unlocked::<Read>(read);
}

/// `design.read`.
pub(super) fn read(ctx: &mut Unlocked, p: ReadIn) -> Result<ReadOut, BusError> {
    let whole = p.nodes.is_none();
    let got = get(ctx, GetIn { design_id: p.design_id, page: p.page, pages_only: None, nodes: p.nodes, since_rev: None, parts: None })?;
    let parts = if whole { ctx.read(|conn| kept(conn, got.design.id).bus())? } else { BTreeMap::new() };
    let nodes = serde_json::to_value(&got).map_err(|why| BusError::internal(format!("design {}: its nodes do not write: {why}", p.design_id)))?;
    let markup = markup::write(nodes["nodes"].as_array().map(Vec::as_slice).unwrap_or_default());
    Ok(ReadOut { design_id: got.design.id, title: got.design.title, rev: got.design.rev, markup, colors: got.colors, styles: got.styles, parts })
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Reading the markup and placing its parts runs before the store is taken.
    #[test]
    fn a_draw_reads_its_markup_outside_the_store_lock() {
        let engine = Engine::new(crate::Instance::Test, crate::Store::open_memory().unwrap());
        assert!(engine.is_staged("design.draw"));
    }

    /// A use of a part the design keeps is placed by what was kept when it was read; a design
    /// whose parts did not read is placed with the store taken.
    #[test]
    fn a_staged_draw_places_its_parts_as_the_design_kept_them() {
        let kept = BTreeMap::from([("tip".to_string(), "<part name=tip><text id=words>Hi</text></part>".to_string())]);
        let staged = stage("<frame id=f><tip id=t/></frame>", Some(kept.clone()));
        assert_eq!(staged.seen.as_ref(), Some(&kept));
        let placed = staged.placed.unwrap();
        // The use is the part's one text, under the use's id.
        assert!(matches!(&placed.els[0].parts[..], [Part::El(text)] if text.tag == "text"), "{placed:?}");
        assert_eq!(staged.taken, HashSet::from(["f".to_string(), "t".to_string()]));
        let unread = stage("<frame id=f/>", None);
        assert!(unread.seen.is_none() && unread.taken.is_empty());
    }

    #[test]
    fn every_id_given_is_gathered_however_deep() {
        let el = |id: usize, inside: Vec<El>| El { tag: "frame".into(), attrs: vec![("id".into(), format!("f{id}"))], parts: inside.into_iter().map(Part::El).collect(), line: 1, open: false };
        let mut deep = el(0, Vec::new());
        for id in 1..300 {
            deep = el(id, vec![deep]);
        }
        let ids = given(&[deep, el(300, Vec::new())]);
        assert_eq!(ids.len(), 301);
        assert!(ids.contains("f0") && ids.contains("f300"));
    }
}

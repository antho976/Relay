//! `rule.*` — the person's rules (docs/V5.md): rows only they change, told to every chat's agent.
use crate::engine::Engine;
use relay_bus::ops::rule::*;
use relay_bus::types::Id;
use relay_bus::{BusError, Empty};
use rusqlite::{Connection, OptionalExtension, params};
use serde_json::json;

/// The most rules kept, and a rule's longest name and text, in characters: every rule that is
/// on is read by every agent at every start.
const RULES: i64 = 50;
const NAME: usize = 80;
const TEXT: usize = 4000;

fn row(row: &rusqlite::Row) -> rusqlite::Result<Rule> {
    Ok(Rule { id: row.get(0)?, name: row.get(1)?, text: row.get(2)?, project_id: row.get(3)?, on: row.get(4)?, updated_at: row.get(5)? })
}

const COLUMNS: &str = "id, name, text, project_id, enabled, updated_at";

fn by_id(conn: &Connection, id: Id) -> Result<Rule, BusError> {
    conn.prepare_cached(&format!("SELECT {COLUMNS} FROM rules WHERE id = ?1")).map_err(crate::engine::internal)?
        .query_row([id], row).optional().map_err(crate::engine::internal)?
        .ok_or_else(|| BusError::not_found("rule.not_found", format!("no rule {id}")))
}

/// Every rule, or with a project those a chat there is told about: every project's and its own.
fn list(conn: &Connection, project_id: Option<Id>) -> Result<Vec<Rule>, BusError> {
    let mut stmt = conn
        .prepare_cached(&format!("SELECT {COLUMNS} FROM rules WHERE ?1 IS NULL OR project_id IS NULL OR project_id = ?1 ORDER BY project_id IS NOT NULL, id"))
        .map_err(crate::engine::internal)?;
    let rules = stmt.query_map([project_id], row).map_err(crate::engine::internal)?.collect::<rusqlite::Result<Vec<_>>>().map_err(crate::engine::internal)?;
    Ok(rules)
}

/// The rules that are on for a chat in `project_id`, as it is told them: name and text, those
/// of every project first.
pub(crate) fn told(conn: &Connection, project_id: Id) -> Result<Vec<(String, String)>, BusError> {
    Ok(list(conn, Some(project_id))?.into_iter().filter(|rule| rule.on).map(|rule| (rule.name, rule.text)).collect())
}

pub fn register(e: &mut Engine) {
    e.register::<List>(|ctx, p| Ok(ListOut { rules: list(ctx.tx(), p.project_id)? }));
    e.register::<Set>(|ctx, p| {
        let name = p.name.as_deref().map(str::trim);
        let text = p.text.as_deref().map(str::trim);
        if name.is_some_and(|name| name.is_empty() || name.chars().count() > NAME) {
            return Err(BusError::invalid("rule.name", format!("a rule's name is 1 to {NAME} characters")));
        }
        if text.is_some_and(|text| text.is_empty() || text.chars().count() > TEXT) {
            return Err(BusError::invalid("rule.text", format!("a rule's text is 1 to {TEXT} characters: every agent reads it at every start")));
        }
        if let Some(Some(project)) = p.project_id {
            let known: bool = ctx.tx().query_row("SELECT EXISTS(SELECT 1 FROM projects WHERE id = ?1)", [project], |r| r.get(0)).map_err(crate::engine::internal)?;
            if !known {
                return Err(BusError::not_found("project.not_found", format!("no project {project}")));
            }
        }
        let id = match p.id {
            Some(id) => {
                let old = by_id(ctx.tx(), id)?;
                ctx.tx().execute(
                    "UPDATE rules SET name = ?1, text = ?2, project_id = ?3, enabled = ?4, updated_at = ?5 WHERE id = ?6",
                    params![name.unwrap_or(&old.name), text.unwrap_or(&old.text), p.project_id.unwrap_or(old.project_id), p.on.unwrap_or(old.on), ctx.now, id],
                ).map_err(crate::engine::internal)?;
                id
            }
            None => {
                let (Some(name), Some(text)) = (name, text) else {
                    return Err(BusError::invalid("rule.new", "a new rule needs a name and its text"));
                };
                let kept: i64 = ctx.tx().query_row("SELECT COUNT(*) FROM rules", [], |r| r.get(0)).map_err(crate::engine::internal)?;
                if kept >= RULES {
                    return Err(BusError::invalid("rule.many", format!("{RULES} rules are kept at most: delete one, or fold two into one")));
                }
                ctx.tx().execute(
                    "INSERT INTO rules(name, text, project_id, enabled, created_at, updated_at) VALUES (?1, ?2, ?3, ?4, ?5, ?5)",
                    params![name, text, p.project_id.flatten(), p.on.unwrap_or(true), ctx.now],
                ).map_err(crate::engine::internal)?;
                ctx.tx().last_insert_rowid()
            }
        };
        changed(ctx)?;
        ctx.emit("rule.changed", json!({"id": id}));
        by_id(ctx.tx(), id)
    });
    e.register::<Delete>(|ctx, p| {
        by_id(ctx.tx(), p.id)?;
        ctx.tx().execute("DELETE FROM rules WHERE id = ?1", [p.id]).map_err(crate::engine::internal)?;
        changed(ctx)?;
        ctx.emit("rule.changed", json!({"id": p.id, "deleted": true}));
        Ok(Empty {})
    });
}

/// The chats that run are told once, with the person's next message, what the rules are now.
fn changed(ctx: &crate::engine::Ctx) -> Result<(), BusError> {
    let engine = ctx.engine();
    for project in crate::chat::live_projects(engine) {
        let rules = told(ctx.tx(), project)?;
        crate::chat::rules_changed(engine, project, crate::told::rules(&rules));
    }
    Ok(())
}

//! `shared.*` (D175): big files every checkout of a project sees, each with who put it there, when
//! and from which commit. The copy is made with the store released; only the rename into place and
//! the row happen inside the transaction.

use crate::engine::{Ctx, Engine, IntoBus};
use crate::sessions;
use relay_bus::error::BusError;
use relay_bus::ops::shared::*;
use relay_bus::types::{Id, Project};
use rusqlite::{params, Connection, OptionalExtension};
use serde_json::json;
use std::path::{Component, Path, PathBuf};

const NOTE_MAX: usize = 500;
/// A listing stops here: the folder holds files, not a tree to walk for ever.
const LIST_MAX: usize = 5000;
/// What a copy on its way in is called until it is renamed into place.
const PARTIAL: &str = ".relay-partial-";

/// The project's shared folder: `.relay/shared/` in its main checkout, which git ignores.
pub fn dir(project: &Project) -> PathBuf {
    dir_of(Path::new(&project.path))
}

pub fn dir_of(project_path: &Path) -> PathBuf {
    project_path.join(".relay").join("shared")
}

/// A copy made off the lock, removed unless it was put in place.
pub struct Staged {
    partial: PathBuf,
    kept: bool,
    project: Project,
    name: String,
    size: u64,
    session: Option<(Id, String)>,
    commit: Option<String>,
    branch: Option<String>,
}

impl Drop for Staged {
    fn drop(&mut self) {
        if !self.kept {
            let _ = std::fs::remove_file(&self.partial);
        }
    }
}

pub fn register(e: &mut Engine) {
    e.register_staged::<Put, Staged>(
        |ctx, p| {
            let session_id = ctx.actor_session_id();
            let agent = ctx.actor.is_agent();
            let (project, session, worktree) = ctx.read(|conn| {
                let project = crate::handlers::workspace::get_project(conn, p.project_id)?;
                match session_id {
                    Some(id) => {
                        let row = sessions::by_id(conn, id)?.ok_or_else(|| BusError::actor("bound session vanished"))?.session;
                        if row.project_id != project.id {
                            return Err(BusError::not_own("project"));
                        }
                        Ok((project, Some((id, row.name)), PathBuf::from(row.worktree)))
                    }
                    None if agent => Err(BusError::actor("agent actor is not bound to a live session")),
                    None => {
                        let path = PathBuf::from(&project.path);
                        Ok((project, None, path))
                    }
                }
            })?;
            let source = Path::new(&p.path);
            let source = if source.is_absolute() { source.to_path_buf() } else { worktree.join(source) };
            let meta = std::fs::metadata(&source).map_err(|error| BusError::not_found("shared.source", format!("{}: {error}", source.display())))?;
            if !meta.is_file() {
                return Err(BusError::invalid("shared.source", format!("{} is not a file; share a folder as an archive, or its files one by one", source.display())));
            }
            let default = source.file_name().map(|name| name.to_string_lossy().into_owned()).unwrap_or_default();
            let name = name(p.name.as_deref().unwrap_or(&default))?;
            let dir = dir(&project);
            let target = dir.join(&name);
            std::fs::create_dir_all(target.parent().unwrap_or(&dir)).map_err(|error| BusError::unavailable("shared.write", error.to_string()))?;
            // A folder along the way that is a link would put the file anywhere.
            if std::fs::canonicalize(target.parent().unwrap_or(&dir)).ok().is_none_or(|parent| !parent.starts_with(std::fs::canonicalize(&dir).unwrap_or_default())) {
                return Err(BusError::invalid("shared.name", format!("{name} leads out of the shared folder")));
            }
            let partial = target.with_file_name(format!("{PARTIAL}{}", uuid::Uuid::new_v4()));
            let mut staged = Staged { partial, kept: false, project, name, size: 0, session, commit: None, branch: None };
            staged.size = std::fs::copy(&source, &staged.partial).map_err(|error| BusError::unavailable("shared.write", format!("copying {}: {error}", source.display())))?;
            // What the checkout was at: the commit the file came from, as far as anyone can say.
            let git = |args: &[&str]| crate::worktree::git_mutate(&worktree, args).ok().map(|out| out.trim().to_string()).filter(|out| !out.is_empty());
            staged.commit = git(&["rev-parse", "HEAD"]);
            staged.branch = git(&["rev-parse", "--abbrev-ref", "HEAD"]).filter(|branch| branch != "HEAD");
            Ok(staged)
        },
        |ctx: &mut Ctx, p, mut staged| {
            ctx.set_project(staged.project.id);
            let note = p.note.map(|note| note.trim().to_string()).filter(|note| !note.is_empty());
            if note.as_ref().is_some_and(|note| note.chars().count() > NOTE_MAX) {
                return Err(BusError::invalid("shared.note", format!("a note is a line, at most {NOTE_MAX} characters")));
            }
            let target = dir(&staged.project).join(&staged.name);
            let had: Option<Option<String>> = ctx.tx().prepare_cached("SELECT session FROM shared_files WHERE project_id=?1 AND name=?2").bus()?
                .query_row(params![staged.project.id, staged.name], |r| r.get(0)).optional().bus()?;
            let mine = staged.session.as_ref().map(|(_, name)| name.clone());
            let there = had.is_some() || target.exists();
            if there {
                let theirs = match &had { Some(maker) => *maker != mine && staged.session.is_some(), None => staged.session.is_some() };
                if theirs {
                    let who = had.flatten().unwrap_or_else(|| "someone, by hand".into());
                    return Err(BusError::conflict("shared.taken", format!("{} is {who}'s; share yours under another name", staged.name)));
                }
                if !p.replace.unwrap_or(false) {
                    return Err(BusError::conflict("shared.exists", format!("{} is already shared; pass replace to put this one in its place", staged.name)));
                }
            }
            std::fs::rename(&staged.partial, &target).map_err(|error| BusError::unavailable("shared.write", error.to_string()))?;
            staged.kept = true;
            ctx.tx().execute(
                "INSERT INTO shared_files(project_id,name,size,session_id,session,commit_sha,branch,note,made_at) VALUES (?1,?2,?3,?4,?5,?6,?7,?8,?9)
                 ON CONFLICT(project_id,name) DO UPDATE SET size=excluded.size, session_id=excluded.session_id, session=excluded.session,
                   commit_sha=excluded.commit_sha, branch=excluded.branch, note=excluded.note, made_at=excluded.made_at",
                params![staged.project.id, staged.name, staged.size as i64, staged.session.as_ref().map(|(id, _)| *id), mine, staged.commit, staged.branch, note, ctx.now],
            ).bus()?;
            ctx.emit("shared.changed", json!({"project_id": staged.project.id, "name": staged.name}));
            Ok(File {
                name: staged.name.clone(), size: staged.size, made_by: mine, made_at: Some(ctx.now.clone()),
                commit: staged.commit.clone(), branch: staged.branch.clone(), note, recorded: true,
            })
        },
    );

    // A walk of the folder: never with the store held.
    e.register_unlocked::<List>(|ctx, p| {
        let session = ctx.actor_session_id();
        let agent = ctx.actor.is_agent();
        let (project, rows) = ctx.read(|conn| {
            let project = crate::handlers::workspace::get_project(conn, p.project_id)?;
            confine(conn, session, agent, project.id)?;
            Ok((project.clone(), recorded(conn, project.id)?))
        })?;
        let dir = dir(&project);
        let mut found = Vec::new();
        walk(&dir, &dir, &mut found);
        let files = found.into_iter().map(|(name, size)| match rows.iter().find(|row| row.name == name) {
            Some(row) => File { size, recorded: true, ..row.clone() },
            None => File { name, size, made_by: None, made_at: None, commit: None, branch: None, note: None, recorded: false },
        }).collect();
        Ok(ListOut { dir: dir.display().to_string(), files })
    });

    e.register::<Remove>(|ctx: &mut Ctx, p| {
        let project = crate::handlers::workspace::get_project(ctx.tx(), p.project_id)?;
        ctx.set_project(project.id);
        let name = name(&p.name)?;
        let maker: Option<Option<String>> = ctx.tx().prepare_cached("SELECT session FROM shared_files WHERE project_id=?1 AND name=?2").bus()?
            .query_row(params![project.id, name], |r| r.get(0)).optional().bus()?;
        if let Some(id) = ctx.actor_session_id() {
            let me = sessions::by_id(ctx.tx(), id)?.ok_or_else(|| BusError::actor("bound session vanished"))?.session;
            if me.project_id != project.id {
                return Err(BusError::not_own("project"));
            }
            if maker.as_ref().is_none_or(|maker| maker.as_deref() != Some(me.name.as_str())) {
                return Err(BusError::not_own("shared file").with_hint("only the session that shared it, or the person, removes it"));
            }
        } else if ctx.actor.is_agent() {
            return Err(BusError::actor("agent actor is not bound to a live session"));
        }
        let target = dir(&project).join(&name);
        match std::fs::remove_file(&target) {
            Ok(()) => {}
            Err(error) if error.kind() == std::io::ErrorKind::NotFound && maker.is_some() => {}
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => return Err(BusError::not_found("shared.not_found", format!("{name} is not shared"))),
            Err(error) => return Err(BusError::unavailable("shared.write", error.to_string())),
        }
        ctx.tx().execute("DELETE FROM shared_files WHERE project_id=?1 AND name=?2", params![project.id, name]).bus()?;
        ctx.emit("shared.changed", json!({"project_id": project.id, "name": name}));
        Ok(relay_bus::Empty {})
    });
}

/// A name in the shared folder: relative, plain parts, none hidden or reaching out.
fn name(raw: &str) -> Result<String, BusError> {
    let raw = raw.trim().trim_start_matches("./");
    let bad = || BusError::invalid("shared.name", format!("{raw:?} is not a name for a shared file: relative, no `..`, no part starting with a dot"));
    if raw.is_empty() || raw.len() > 400 || raw.contains('\n') || raw.ends_with('/') {
        return Err(bad());
    }
    for part in Path::new(raw).components() {
        let Component::Normal(part) = part else { return Err(bad()) };
        if part.to_string_lossy().starts_with('.') {
            return Err(bad());
        }
    }
    Ok(raw.to_string())
}

fn confine(conn: &Connection, session: Option<Id>, agent: bool, project: Id) -> Result<(), BusError> {
    match session {
        Some(id) if sessions::by_id(conn, id)?.ok_or_else(|| BusError::actor("bound session vanished"))?.session.project_id != project => Err(BusError::not_own("project")),
        None if agent => Err(BusError::actor("agent actor is not bound to a live session")),
        _ => Ok(()),
    }
}

fn recorded(conn: &Connection, project: Id) -> Result<Vec<File>, BusError> {
    let mut stmt = conn.prepare_cached("SELECT name,size,session,made_at,commit_sha,branch,note FROM shared_files WHERE project_id=?1 ORDER BY name").bus()?;
    let rows = stmt.query_map([project], |r| Ok(File {
        name: r.get(0)?, size: r.get::<_, i64>(1)? as u64, made_by: r.get(2)?, made_at: r.get(3)?,
        commit: r.get(4)?, branch: r.get(5)?, note: r.get(6)?, recorded: true,
    })).bus()?;
    rows.collect::<rusqlite::Result<Vec<_>>>().bus()
}

/// Every file under `at`, by its name from `root`, links and copies on their way in left out.
fn walk(root: &Path, at: &Path, found: &mut Vec<(String, u64)>) {
    let Ok(entries) = std::fs::read_dir(at) else { return };
    let mut entries: Vec<_> = entries.flatten().collect();
    entries.sort_by_key(|entry| entry.file_name());
    for entry in entries {
        if found.len() >= LIST_MAX {
            return;
        }
        let path = entry.path();
        let Ok(meta) = std::fs::symlink_metadata(&path) else { continue };
        let leaf = entry.file_name().to_string_lossy().into_owned();
        if leaf.starts_with('.') {
            continue;
        }
        if meta.is_dir() {
            walk(root, &path, found);
        } else if meta.is_file() {
            if let Ok(name) = path.strip_prefix(root) {
                found.push((name.to_string_lossy().into_owned(), meta.len()));
            }
        }
    }
}

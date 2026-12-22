//! `undo.*`: going back to the files before a turn. The points themselves are `crate::undo`.

use crate::engine::{Ctx, Engine, Unlocked};
use crate::sessions;
use crate::undo;
use relay_bus::error::BusError;
use relay_bus::ops::undo::{Back, BackIn, Copies, CopiesOut, Copy, LeftOut, Look, Points, PointsOut, Restore, RestoreOut, UndoOut};
use relay_bus::types::{Session, SessionState};
use std::path::{Path, PathBuf};

fn session(ctx: &Unlocked, name: &str) -> Result<Session, BusError> {
    ctx.read(|conn| Ok(sessions::by_name(conn, name)?.session))
}

fn go(ctx: &Unlocked, p: &BackIn, look: bool) -> Result<UndoOut, BusError> {
    let session = session(ctx, &p.session)?;
    let own = ctx.actor.is_agent();
    // A chat's agent runs between its turns too; one in a terminal is running while it works.
    let working = if crate::chat::is_live(ctx.engine(), session.id) { crate::chat::working(ctx.engine(), session.id) } else { matches!(session.state, SessionState::Running | SessionState::Spawning) };
    if working && !own && !look {
        return Err(BusError::conflict("undo.running", format!("{} is at work on these files", session.name)).with_hint("stop its turn first, or wait for it to end"));
    }
    let engine = ctx.engine().arc().ok_or_else(|| BusError::internal("the engine is stopping"))?;
    undo::back(&engine, session.id, Path::new(&session.worktree), p.point, p.paths.as_deref(), look, own)
}

fn restore(ctx: &Unlocked, name: &str, copy: u32, paths: &[String]) -> Result<RestoreOut, BusError> {
    let session = session(ctx, name)?;
    let none = || BusError::not_found("undo.copy_unknown", format!("no copies {copy} of files in {}", session.worktree)).with_hint("undo.copies lists them");
    let dir = undo::aside_dir(ctx.engine()).ok_or_else(none)?;
    let only: Vec<PathBuf> = paths.iter().map(PathBuf::from).collect();
    if !undo::aside::list(&dir, Path::new(&session.worktree)).iter().any(|copies| copies.n == copy) {
        return Err(none());
    }
    let done = undo::aside::restore(&dir, Path::new(&session.worktree), &ctx.actor.to_string(), copy, &only)
        .map_err(|why| BusError::conflict("undo.restore", format!("nothing was put back: {why}")))?;
    Ok(RestoreOut {
        files: done.files.iter().map(|path| path.display().to_string()).collect(),
        left: done.left.into_iter().map(|(path, why)| LeftOut { path: path.display().to_string(), why }).collect(),
        undo: done.undo,
    })
}

pub fn register(e: &mut Engine) {
    e.register_unlocked::<Copies>(|ctx, p| {
        let session = session(ctx, &p.session)?;
        let within = p.path.map(PathBuf::from);
        let wanted = |path: &Path| within.as_ref().is_none_or(|within| path.starts_with(within));
        let copies = undo::aside_dir(ctx.engine()).map(|dir| undo::aside::list(&dir, Path::new(&session.worktree))).unwrap_or_default();
        Ok(CopiesOut { copies: copies.into_iter().filter(|copies| copies.files.iter().any(|file| wanted(&file.path))).take(p.limit.unwrap_or(20).clamp(1, 200) as usize).map(|copies| Copy {
            copy: copies.n, files: u32::try_from(copies.files.len()).unwrap_or(u32::MAX), bytes: copies.files.iter().map(undo::aside::Copy::size).sum(),
            paths: copies.files.iter().filter(|file| wanted(&file.path)).take(20).map(|file| file.path.display().to_string()).collect(),
            at: copies.at, by: copies.session,
        }).collect() })
    });
    e.register_staged::<Restore, RestoreOut>(
        |ctx, p| restore(ctx, &p.session, p.copy, p.paths.as_deref().unwrap_or_default()),
        |ctx: &mut Ctx, p, out| {
            let session = sessions::by_name(ctx.tx(), &p.session)?.session;
            ctx.set_project(session.project_id);
            ctx.set_session(session.id);
            ctx.emit("undo.done", serde_json::json!({"session": session.name, "session_id": session.id, "copy": p.copy, "files": out.files.len()}));
            Ok(out)
        },
    );
    e.register_unlocked::<Points>(|ctx, p| {
        let session = session(ctx, &p.session)?;
        Ok(PointsOut { points: undo::points(ctx.engine(), session.id, Path::new(&session.worktree), p.limit.unwrap_or(20).clamp(1, 100) as usize) })
    });
    e.register_unlocked::<Look>(|ctx, p| go(ctx, &p, true));
    // The files are read and written with the store released.
    e.register_staged::<Back, UndoOut>(
        |ctx, p| go(ctx, p, false),
        |ctx: &mut Ctx, p, out| {
            let session = sessions::by_name(ctx.tx(), &p.session)?.session;
            ctx.set_project(session.project_id);
            ctx.set_session(session.id);
            if !ctx.actor.is_agent() && !out.files.is_empty() {
                let (id, told, ctx_now) = (session.id, out.clone(), ctx.now.clone());
                if crate::chat::is_live(ctx.engine(), id) || !matches!(session.state, SessionState::Idle | SessionState::Blocked) {
                    ctx.after_commit(move |engine| undo::tell(&engine, id, &told));
                } else if let Some(text) = undo::words(&told) {
                    // In a terminal it reads its mail: not priority, since nothing waits on it.
                    if let Some(message) = super::notes::send_system(ctx.tx(), session.project_id, &session.name, &format!("Relay: {text}"), None, &ctx_now)? {
                        ctx.emit("mailbox.new", serde_json::to_value(message).map_err(crate::engine::internal)?);
                    }
                }
            }
            ctx.emit("undo.done", serde_json::json!({"session": session.name, "session_id": session.id, "point": out.point, "files": out.files.len()}));
            Ok(out)
        },
    );
}

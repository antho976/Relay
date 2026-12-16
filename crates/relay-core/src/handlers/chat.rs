//! `chat.*` — an agent session run as a chat (docs/V5.md).
//!
//! A chat's events live in `chats.db` behind their own mutex (`crate::chat`), so the reads run
//! unlocked. `chat.write` is staged like a launch, since it may be one: the hooks, the brief and
//! a first read of the session's log happen with the store released, and the transaction only
//! starts the agent and stores the words. Nothing is written to an agent's pipe while the
//! store is held: that happens after the commit.

use crate::chat;
use crate::engine::{Ctx, Engine};
use crate::sessions;
use relay_bus::ops::chat::*;
use relay_bus::types::Session;
use relay_bus::{BusError, Empty};
use relay_chat::Who;
use rusqlite::Connection;

/// What `chat.write` found before its transaction.
enum Staged {
    /// An agent runs for the session as a chat: it takes the words.
    Live,
    /// None does: this launch starts one.
    Launch(Box<super::session::PreparedLaunch>),
}

/// The session `name`, if it can be a chat.
fn chat_session(conn: &Connection, name: &str) -> Result<Session, BusError> {
    let session = sessions::by_name(conn, name)?.session;
    if !chat::is_chat(&session) {
        return Err(BusError::invalid("chat.not_chat", format!("session {name} is not a chat: only an agent Claude runs is")));
    }
    Ok(session)
}

pub fn register(e: &mut Engine) {
    e.register_unlocked::<List>(|ctx, p| {
        let sessions: Vec<Session> = ctx.read(|conn| {
            let mut stmt = conn
                .prepare_cached("SELECT * FROM sessions WHERE provider = 'claude' AND state != 'closed' AND (?1 IS NULL OR project_id = ?1)")
                .map_err(crate::engine::internal)?;
            let rows = stmt.query_map([p.project_id], sessions::row).map_err(crate::engine::internal)?;
            rows.map(|row| row.map(|row| row.session)).collect::<Result<_, _>>().map_err(crate::engine::internal)
        })?;
        let engine = ctx.engine();
        let kept = chat::with_db(engine, |db| db.all())?;
        let mut chats: Vec<ChatView> = sessions.iter().map(|s| chat::view(engine, s, kept.get(&s.id))).collect();
        chats.sort_by(|a, b| b.updated_at.cmp(&a.updated_at).then(b.session_id.cmp(&a.session_id)));
        Ok(ListOut { chats })
    });
    e.register_unlocked::<Get>(|ctx, p| {
        let session = ctx.read(|conn| chat_session(conn, &p.session))?;
        let engine = ctx.engine();
        // What a terminal wrote that the chat does not hold yet: megabytes of log on a first
        // read, with nothing locked but the chats' own file for the insert.
        chat::sync(engine, &session);
        let (kept, page) = chat::with_db(engine, |db| Ok((db.kept(session.id)?, db.page(session.id, p.after, p.before, chat::GET_BUDGET)?)))?;
        Ok(GetOut { chat: chat::view(engine, &session, kept.as_ref()), events: page.events, earlier: page.earlier, later: page.later })
    });
    e.register_unlocked::<Tally>(|ctx, p| {
        let session = ctx.read(|conn| chat_session(conn, &p.session))?;
        let engine = ctx.engine();
        let mut tally = chat::tally(engine, session.id)?;
        let kept = chat::with_db(engine, |db| db.kept(session.id))?;
        let chat = chat::view(engine, &session, kept.as_ref());
        if chat.state == "working" {
            tally.until(relay_chat::millis(&crate::time::now()).unwrap_or(0));
        }
        Ok(TallyOut { chat, tally: serde_json::to_value(&tally).map_err(crate::engine::internal)? })
    });
    e.register_staged::<Write, _>(|ctx, p| {
        let text = p.text.trim();
        if text.is_empty() || text.chars().count() > chat::MAX_TEXT {
            return Err(BusError::invalid("chat.text", format!("text is the words to write: not empty, at most {} characters", chat::MAX_TEXT)));
        }
        let session = ctx.read(|conn| chat_session(conn, &p.session))?;
        if chat::is_live(ctx.engine(), session.id) {
            return Ok(Staged::Live);
        }
        // One session never runs in both.
        if ctx.engine().pty(session.id).is_some_and(|pty| !pty.exited()) {
            return Err(BusError::conflict("chat.in_terminal", format!("session {} runs in a terminal", session.name))
                .with_hint("park it there first (session.park), then write: the chat carries its conversation on"));
        }
        chat::sync(ctx.engine(), &session);
        Ok(Staged::Launch(Box::new(super::session::stage_chat_launch(ctx, &p.session)?)))
    }, |ctx: &mut Ctx, p, staged| {
        let session = match staged {
            Staged::Launch(prepared) => super::session::finish_chat_launch(ctx, *prepared)?,
            Staged::Live => chat_session(ctx.tx(), &p.session)?,
        };
        let (seq, deliver) = chat::say(ctx.engine(), session.id, p.text.trim(), Who::Person).ok_or_else(|| {
            BusError::conflict("chat.agent_gone", "The agent left as this was written").with_hint("write it again: the chat resumes")
        })?;
        ctx.after_commit(deliver);
        let kept = chat::with_db(ctx.engine(), |db| db.kept(session.id))?;
        Ok(WriteOut { chat: chat::view(ctx.engine(), &session, kept.as_ref()), seq })
    });
    e.register::<Stop>(|ctx, p| {
        let session = chat_session(ctx.tx(), &p.session)?;
        let stopped = chat::working(ctx.engine(), session.id);
        if stopped {
            let id = session.id;
            ctx.after_commit(move |engine| chat::stop(&engine, id));
        }
        Ok(StopOut { stopped })
    });
    e.register::<Answer>(|ctx, p| {
        let session = chat_session(ctx.tx(), &p.session)?;
        let deliver = chat::answer(ctx.engine(), session.id, &p.ask, p.allow, p.reason.as_deref())?;
        ctx.after_commit(deliver);
        Ok(Empty {})
    });
}

//! `chat.*` — an agent session run as a chat (docs/V5.md).
//!
//! A chat's events live in `chats.db` behind their own mutex (`crate::chat`), so the reads run
//! unlocked. `chat.write` is staged like a launch, since it may be one: the hooks, the brief and
//! a first read of the session's log happen with the store released, and the transaction only
//! starts the agent and stores the words. Nothing is written to an agent's pipe while the
//! store is held: that happens after the commit.

use crate::chat;
use crate::engine::{Ctx, Engine};
use crate::handlers::design::ready::Ready;
use crate::sessions;
use crate::split;
use relay_bus::ops::chat::*;
use relay_bus::types::Session;
use relay_bus::{BusError, Empty};
use relay_chat::Who;
use rusqlite::{Connection, OptionalExtension, params};
use serde_json::json;
use std::path::Path;

/// The most steps a plan holds, the most files one step names, and a step's longest line.
const PLAN_STEPS: usize = 60;
const STEP_FILES: usize = 40;
const STEP_TEXT: usize = 300;

/// A session's plan as it was last written, and when.
pub(crate) fn plan_of(conn: &Connection, session_id: i64) -> Result<(Vec<Step>, Option<String>), BusError> {
    let kept: Option<(String, String)> = conn
        .prepare_cached("SELECT steps, updated_at FROM chat_plans WHERE session_id = ?1").map_err(crate::engine::internal)?
        .query_row([session_id], |row| Ok((row.get(0)?, row.get(1)?))).optional().map_err(crate::engine::internal)?;
    Ok(match kept {
        Some((steps, at)) => (serde_json::from_str(&steps).unwrap_or_default(), Some(at)),
        None => (Vec::new(), None),
    })
}

/// Keeps a session's plan as `steps`.
pub(crate) fn keep_plan(conn: &Connection, session_id: i64, steps: &[Step], now: &str) -> Result<(), BusError> {
    conn.execute(
        "INSERT INTO chat_plans(session_id, steps, updated_at) VALUES (?1, ?2, ?3)
         ON CONFLICT(session_id) DO UPDATE SET steps = excluded.steps, updated_at = excluded.updated_at",
        params![session_id, serde_json::to_string(steps).map_err(crate::engine::internal)?, now],
    ).map_err(crate::engine::internal)?;
    Ok(())
}

/// Makes `files` what a session holds, in place of what it held before.
pub(crate) fn hold<T: AsRef<str>>(conn: &Connection, project_id: i64, session_id: i64, session: &str, files: &[T], now: &str) -> Result<(), BusError> {
    conn.execute("DELETE FROM claims WHERE session_id = ?1", [session_id]).map_err(crate::engine::internal)?;
    for file in files {
        conn.execute(
            "INSERT INTO claims(project_id, session_id, session, path, symbol, note, created_at, updated_at) VALUES (?1, ?2, ?3, ?4, '', 'plan', ?5, ?5)",
            params![project_id, session_id, session, file.as_ref(), now],
        ).map_err(crate::engine::internal)?;
    }
    Ok(())
}

/// What `chat.write` found before its transaction.
enum Staged {
    /// An agent runs for the session as a chat: it takes the words.
    Live,
    /// None does: this launch starts one.
    Launch(Box<super::session::PreparedLaunch>),
    /// None does, and the chat runs on this model of this PC: it loads first.
    Local(&'static crate::local_models::Model),
    /// None does yet: its checkout is being made (`chat::checkout`), and the words wait for it.
    Making,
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
    e.register_unlocked_text::<Get>(|ctx, p| {
        let session = ctx.read(|conn| chat_session(conn, &p.session))?;
        let engine = ctx.engine();
        let budget = p.bytes.map_or(chat::GET_BUDGET, |bytes| (bytes as usize).min(chat::GET_BUDGET));
        // What a terminal wrote that the chat does not hold yet: megabytes of log on a first
        // read, with nothing locked but the chats' own file for the insert.
        chat::sync(engine, &session);
        let (kept, page) = chat::with_db(engine, |db| Ok((db.kept(session.id)?, db.page(session.id, p.after, p.before, budget)?)))?;
        page.answer(&chat::view(engine, &session, kept.as_ref())).map_err(crate::engine::internal)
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
        let (tmp_bytes, tmp_all_bytes) = crate::chat_tmp::held(engine, &session.name);
        Ok(TallyOut { chat, tally: serde_json::to_value(&tally).map_err(crate::engine::internal)?, tmp_bytes, tmp_all_bytes, tmp_limit_bytes: crate::chat_tmp::CHAT_LIMIT })
    });
    e.register_staged::<Write, _>(|ctx, p| {
        let (text, sent) = (p.text.trim(), p.pictures.as_deref().unwrap_or_default());
        if (text.is_empty() && sent.is_empty()) || text.chars().count() > chat::MAX_TEXT {
            return Err(BusError::invalid("chat.text", format!("text is the words to write: not empty unless a picture goes with it, at most {} characters", chat::MAX_TEXT)));
        }
        if let Some(about) = &p.about {
            let within = |words: &str, most: usize| !words.trim().is_empty() && words.chars().count() <= most;
            if !within(&about.label, 120) || !within(&about.told, 2000) {
                return Err(BusError::invalid("chat.about", "about is a label of at most 120 characters to show, and at most 2000 to tell the agent: neither empty"));
            }
        }
        let session = ctx.read(|conn| chat_session(conn, &p.session))?;
        let local = chat::local::model_of(&session);
        if local.is_some() && !sent.is_empty() {
            return Err(BusError::invalid("chat.pictures", "A model on this PC reads no pictures").with_hint("send the words alone, or ask in a chat Claude answers"));
        }
        let live = chat::is_live(ctx.engine(), session.id);
        // One session never runs in both.
        if !live && ctx.engine().pty(session.id).is_some_and(|pty| !pty.exited()) {
            return Err(BusError::conflict("chat.in_terminal", format!("session {} runs in a terminal", session.name))
                .with_hint("park it there first (session.park), then write: the chat carries its conversation on"));
        }
        // Copied now, with nothing locked: megabytes, from wherever they were dropped.
        let pictures = chat::keep_pictures(ctx.engine(), &session.name, sent)?;
        // What a drawing takes, so its agent need not look it up first.
        let ready = if local.is_some() { Ready::default() } else { super::design::ready::ready(ctx, &session, text, p.about.as_ref()) };
        if live {
            let lead = crate::past::lead(ctx.engine(), &session, text);
            return Ok((Staged::Live, pictures, lead, ready));
        }
        // A model on this PC loads first, on a thread of its own: the words are stored now.
        if let Some(model) = local {
            return Ok((Staged::Local(model), pictures, None, ready));
        }
        if chat::checkout::making(ctx.engine(), session.id) {
            let lead = crate::past::lead(ctx.engine(), &session, text);
            return Ok((Staged::Making, pictures, lead, ready));
        }
        super::session::checkout_missing(ctx, &p.session)?;
        chat::sync(ctx.engine(), &session);
        let lead = crate::past::lead(ctx.engine(), &session, text);
        Ok((Staged::Launch(Box::new(super::session::stage_chat_launch(ctx, &p.session)?)), pictures, lead, ready))
    }, |ctx: &mut Ctx, p, (staged, pictures, lead, ready)| {
        let launched = matches!(staged, Staged::Launch(_));
        let session = match staged {
            Staged::Launch(prepared) => super::session::finish_chat_launch(ctx, *prepared)?,
            Staged::Live => chat_session(ctx.tx(), &p.session)?,
            Staged::Making => {
                let session = chat_session(ctx.tx(), &p.session)?;
                // Made meanwhile, its agent takes the words as any running one does.
                if let Some(seq) = chat::checkout::keep(ctx.engine(), &session, p.text.trim(), p.about.as_ref(), pictures.clone(), lead.as_deref(), &ready)? {
                    let id = session.id;
                    ctx.after_commit(move |engine| chat::emit_changed(&engine, id));
                    let kept = chat::with_db(ctx.engine(), |db| db.kept(session.id))?;
                    return Ok(WriteOut { chat: chat::view(ctx.engine(), &session, kept.as_ref()), seq });
                }
                session
            }
            Staged::Local(model) => {
                let session = chat_session(ctx.tx(), &p.session)?;
                // Its agent started meanwhile: it takes the words as any running one does.
                if !chat::is_live(ctx.engine(), session.id) {
                    let (seq, load) = chat::local::begin(ctx.engine(), &session, model, p.text.trim(), p.about.as_ref())?;
                    ctx.after_commit(load);
                    let kept = chat::with_db(ctx.engine(), |db| db.kept(session.id))?;
                    return Ok(WriteOut { chat: chat::view(ctx.engine(), &session, kept.as_ref()), seq });
                }
                session
            }
        };
        // Mail that came while no agent ran for the chat goes with the person's words.
        let said = chat::waiting_mail(ctx.tx(), session.id, &ctx.now).and_then(|(also, ids)| {
            // And what this project's past holds that bears on them.
            let also = [also, lead].into_iter().flatten().reduce(|mail, lead| format!("{mail}]\n\n[Relay: {lead}"));
            let said = chat::say_with(ctx.engine(), session.id, p.text.trim(), Who::Person, also, p.about.as_ref(), pictures, &ready).ok_or_else(|| {
                BusError::conflict("chat.agent_gone", "The agent left as this was written").with_hint("write it again: the chat resumes")
            })?;
            Ok((said, ids))
        });
        let ((seq, deliver), ids) = match said {
            Ok(said) => said,
            // The agent this request started goes with it: its session's row is rolled back,
            // and nothing would ever close it.
            Err(error) => {
                if launched {
                    chat::abandon(ctx.engine(), session.id, ctx.req_id);
                }
                return Err(error);
            }
        };
        for id in ids {
            ctx.emit("mailbox.changed", json!({"project_id": session.project_id, "message_id": id, "session": session.name, "acked_at": ctx.now}));
        }
        ctx.after_commit(deliver);
        // The words are said and stored: what the list holds of the chat is no reason to fail.
        let kept = chat::with_db(ctx.engine(), |db| db.kept(session.id)).ok().flatten();
        Ok(WriteOut { chat: chat::view(ctx.engine(), &session, kept.as_ref()), seq })
    });
    e.register::<Plan>(|ctx, p| {
        let sid = ctx.actor_session_id().ok_or_else(|| BusError::actor("chat.plan is a chat's own to write: it needs a bound agent session"))?;
        let own = sessions::by_id(ctx.tx(), sid)?.ok_or_else(|| BusError::actor("bound session vanished"))?.session;
        if p.steps.len() > PLAN_STEPS {
            return Err(BusError::invalid("chat.plan", format!("a plan holds at most {PLAN_STEPS} steps: fold the finished ones into one")));
        }
        let mut steps = Vec::with_capacity(p.steps.len());
        for step in p.steps {
            let text = step.text.trim();
            if text.is_empty() || text.chars().count() > STEP_TEXT || step.files.len() > STEP_FILES {
                return Err(BusError::invalid("chat.plan", format!("a step is one line of at most {STEP_TEXT} characters, with at most {STEP_FILES} files")));
            }
            let files = step.files.iter().map(|raw| super::session::claim_path(raw)).collect::<Result<Vec<_>, _>>()?;
            steps.push(Step { text: text.to_string(), files, state: step.state, chat: None });
        }
        // The parts it split off are in it, as far as their chats are.
        split::mirror(ctx.engine(), sid, &mut steps);
        // What the plan holds: the files of every step not done, each once.
        let mut wanted: Vec<&str> = steps.iter().filter(|step| step.state != StepState::Done).flat_map(|step| step.files.iter().map(String::as_str)).collect();
        wanted.sort_unstable();
        wanted.dedup();
        let mut held = Vec::new();
        for file in &wanted {
            let mut stmt = ctx.tx().prepare_cached(&format!(
                "SELECT DISTINCT c.session FROM claims c JOIN sessions s ON s.id = c.session_id
                 WHERE c.project_id = ?1 AND c.path = ?2 AND c.session_id != ?3 AND NOT {} ORDER BY c.session",
                crate::awareness::claims_stale_sql(4),
            )).map_err(crate::engine::internal)?;
            let by = stmt.query_map(params![own.project_id, file, sid, ctx.now], |row| row.get::<_, String>(0)).map_err(crate::engine::internal)?
                .collect::<rusqlite::Result<Vec<_>>>().map_err(crate::engine::internal)?;
            held.extend(by.into_iter().map(|by| Held { file: file.to_string(), by }));
        }
        // The plan is what the chat holds: it takes the place of what it held before.
        hold(ctx.tx(), own.project_id, sid, &own.name, &wanted, &ctx.now)?;
        let doing: Option<String> = steps.iter().find(|step| step.state == StepState::Doing && step.chat.is_none()).map(|step| step.text.chars().take(200).collect());
        ctx.tx().execute("UPDATE sessions SET intent = ?1, updated_at = ?2 WHERE id = ?3", params![doing, ctx.now, sid]).map_err(crate::engine::internal)?;
        keep_plan(ctx.tx(), sid, &steps, &ctx.now)?;
        let planned = steps.clone();
        ctx.after_commit(move |engine| split::planned(&engine, sid, &planned));
        let updated = sessions::by_id(ctx.tx(), sid)?.ok_or_else(|| BusError::internal("session vanished"))?.session;
        super::session::emit_session(ctx, &updated);
        ctx.emit("overlap.changed", json!({"project_id": own.project_id, "session": own.name, "claimed": wanted}));
        ctx.emit("chat.plan.changed", json!({"project_id": own.project_id, "session": own.name}));
        Ok(PlanOut { steps, held })
    });
    // The parts and the checkout are looked at before the transaction, which only asks the person.
    e.register_staged::<Split, _>(|ctx, p| {
        let sid = ctx.actor_session_id().ok_or_else(|| BusError::actor("chat.split splits a chat's own job: it needs a bound agent session"))?;
        let parts = split::checked(p.parts.clone(), super::session::claim_path)?;
        let (own, project, home) = ctx.read(|conn| {
            let own = sessions::by_id(conn, sid)?.ok_or_else(|| BusError::actor("bound session vanished"))?.session;
            let project = super::workspace::get_project(conn, own.project_id)?;
            let home = super::workspace::is_home(ctx.engine(), conn, own.project_id);
            Ok((own, project, home))
        })?;
        if home || !chat::is_chat(&own) || chat::local::model_of(&own).is_some() {
            return Err(BusError::invalid("chat.split", "only a chat of Claude's that works in a project's folder splits its job"));
        }
        let before = split::unanswered(ctx.engine(), sid)?;
        let folder = Path::new(&own.worktree);
        let shared = split::in_primary(&own.worktree, &project.path);
        if !shared {
            let loose = split::uncommitted(folder, false);
            if !loose.is_empty() {
                return Err(BusError::conflict("chat.split_uncommitted", format!("the parts start from your last commit, and {} is not in it", loose.iter().take(6).cloned().collect::<Vec<_>>().join(", ")))
                    .with_hint("commit what they need, then split"));
            }
        }
        let new = split::new_files(folder, &parts);
        Ok((own, parts, new, before, shared))
    }, |ctx: &mut Ctx, _, (own, parts, new, before, shared)| {
        let mut notes = split::held(ctx.tx(), own.project_id, own.id, &parts, &ctx.now).map_err(crate::engine::internal)?;
        if let Some(before) = before {
            super::ask::take_back(ctx, before)?;
        }
        let n = parts.len();
        let ask = super::ask::ask_for(ctx, format!("Start {n} chats on this, one for each part?"), split::proposal(&parts, &notes, shared), vec![format!("Start the {n} chats"), "Not now".into()])?;
        notes.extend(new);
        let id = ask.id;
        ctx.after_commit(move |engine| split::propose(&engine, &own, id, shared, parts));
        Ok(SplitOut {
            ask_id: id, notes,
            next: "The person is asked. On their yes the chats start by themselves, and you are told once, when all are done. End your turn now, and leave the parts' files alone until then. Split again to change the parts.".into(),
        })
    });
    e.register::<Show>(|ctx, p| {
        let sid = ctx.actor_session_id().ok_or_else(|| BusError::actor("chat.show opens something beside a chat: it needs a bound agent session"))?;
        let own = sessions::by_id(ctx.tx(), sid)?.ok_or_else(|| BusError::actor("bound session vanished"))?.session;
        // Relay sends it to the window, which opens it while the person has this chat in view;
        // it cannot see their screen to say more.
        let shown = |what: &str| format!("Sent to the panel beside this chat: it opens there while the person has the chat in view, \
            and otherwise when they open it. To point at {what} in your reply as well, put its link on a line of its own.");
        let (what, path) = match (p.file, p.change, p.design_id) {
            (Some(file), None, None) => ("file", file),
            (None, Some(change), None) => ("change", change),
            // A design of the chat's own project: the Design tab shows no other's.
            (None, None, Some(id)) => {
                if super::design::live_design(ctx.tx(), id)?.project_id != own.project_id {
                    return Err(BusError::not_found("design.not_found", format!("no design {id} in this chat's project")));
                }
                ctx.emit("chat.show", json!({"project_id": own.project_id, "session": own.name, "what": "design", "design_id": id, "layer": p.layer}));
                return Ok(ShowOut { what: "design".into(), path: None, design_id: Some(id), layer: p.layer, shown: shown("the design") });
            }
            _ => return Err(BusError::invalid("chat.show", "name one thing to show: `file`, `change` or `design_id`")),
        };
        if p.layer.is_some() {
            return Err(BusError::invalid("chat.show", "`layer` goes with `design_id`"));
        }
        // A path of the folder, as a claim's is: the window opens it from the folder's root.
        let path = super::session::claim_path(&path)?;
        // A file that is not there opens nothing. A change may be a file's removal.
        if what == "file" && !own.worktree.is_empty() && !Path::new(&own.worktree).join(&path).exists() {
            return Err(BusError::not_found("chat.show.not_found", format!("there is no {path} in this chat's folder"))
                .with_hint("name it from the folder's root, as `git status` does"));
        }
        ctx.emit("chat.show", json!({"project_id": own.project_id, "session": own.name, "what": what, "path": path}));
        Ok(ShowOut { what: what.into(), path: Some(path), design_id: None, layer: None, shown: shown(if what == "file" { "the file" } else { "its changes" }) })
    });
    e.register::<PlanGet>(|ctx, p| {
        let session = sessions::by_name(ctx.tx(), &p.session)?.session;
        let (steps, updated_at) = plan_of(ctx.tx(), session.id)?;
        Ok(PlanGetOut { steps, updated_at })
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
    // The agent of a chat on a local model, once the model has loaded (`chat::local`), or of one
    // whose checkout has just been made (`chat::checkout`).
    e.register_staged::<Start, _>(|ctx, p| {
        let session = ctx.read(|conn| chat_session(conn, &p.session))?;
        let made = chat::checkout::ready(ctx.engine(), session.id);
        if !made && chat::local::launching(ctx.engine(), session.id).is_none() {
            return Err(BusError::conflict("chat.not_loading", format!("No model has just loaded for the chat of {}, nor its checkout been made", session.name))
                .with_hint("write to the chat (chat.write): it starts the agent"));
        }
        Ok((super::session::stage_chat_launch(ctx, &p.session)?, made))
    }, |ctx: &mut Ctx, _, (prepared, made)| {
        let session = super::session::finish_chat_launch(ctx, prepared)?;
        if made {
            ctx.after_commit(move |engine| chat::checkout::deliver(&engine, session.id));
        } else {
            ctx.after_commit(move |engine| chat::local::deliver(&engine, session.id));
        }
        Ok(Empty {})
    });
    e.register::<Rename>(|ctx, p| {
        let session = chat_session(ctx.tx(), &p.session)?;
        // One line, whatever was pasted.
        let title = p.title.split_whitespace().collect::<Vec<_>>().join(" ");
        if title.is_empty() {
            return Err(BusError::invalid("chat.title", "a chat's name needs a word in it"));
        }
        let chat = chat::rename(ctx.engine(), &session, &title)?;
        let id = session.id;
        ctx.after_commit(move |engine| chat::emit_changed(&engine, id));
        Ok(RenameOut { chat })
    });
    // Another model or effort, for a chat that may have started: the session keeps them, and
    // its agent leaves once nothing is under way, so the next message resumes it on them.
    e.register::<Model>(|ctx, p| {
        let session = chat_session(ctx.tx(), &p.session)?;
        let (model, effort) = (p.model.as_deref(), p.effort.as_deref());
        if chat::local::model_of(&session).is_some() || model.and_then(crate::local_models::find).is_some() {
            return Err(BusError::invalid("chat.model_local", "A chat on a model of this PC stays on it, and one Claude answers stays with Claude")
                .with_hint("start a new chat on the other"));
        }
        if !chat::is_live(ctx.engine(), session.id) && ctx.engine().pty(session.id).is_some_and(|pty| !pty.exited()) {
            return Err(BusError::conflict("chat.in_terminal", format!("session {} runs in a terminal", session.name))
                .with_hint("park it there first (session.park): the chat then runs on the model chosen"));
        }
        crate::providers::validate_options(session.provider, model, effort)?;
        let id = session.id;
        let same = session.model.as_deref() == model && session.effort.as_deref() == effort;
        let session = if same { session } else {
            ctx.tx().execute("UPDATE sessions SET model=?1,effort=?2,updated_at=?3 WHERE id=?4", params![model, effort, ctx.now, id]).map_err(crate::engine::internal)?;
            let session = sessions::by_id(ctx.tx(), id)?.ok_or_else(|| BusError::internal("session vanished"))?.session;
            super::session::emit_session(ctx, &session);
            ctx.after_commit(move |engine| {
                chat::switched(&engine, id);
                chat::emit_changed(&engine, id);
            });
            session
        };
        let after_turn = !same && chat::working(ctx.engine(), id);
        let kept = chat::with_db(ctx.engine(), |db| db.kept(id))?;
        Ok(ModelOut { chat: chat::view(ctx.engine(), &session, kept.as_ref()), after_turn })
    });
    e.register::<Answer>(|ctx, p| {
        let session = chat_session(ctx.tx(), &p.session)?;
        // A proposal of a local model's: approving it applies it, as the person.
        if let Some(proposal) = chat::local::proposal_of(&p.ask) {
            super::thread::answer_for_chat(ctx, session.id, proposal, p.allow)?;
            return Ok(Empty {});
        }
        // Its agent went on without an answer: it hears it as mail, now or with its next words.
        if let Some(text) = chat::answer_aside(ctx.engine(), session.id, &session.name, &p.ask, p.allow, p.reason.as_deref()) {
            if let Some(message) = super::notes::send_system_priority(ctx.tx(), session.project_id, &session.name, &text, None, &ctx.now)? {
                ctx.emit("mailbox.new", serde_json::to_value(message).map_err(crate::engine::internal)?);
            }
            let id = session.id;
            ctx.after_commit(move |engine| chat::emit_changed(&engine, id));
            return Ok(Empty {});
        }
        let deliver = chat::answer(ctx.engine(), session.id, &p.ask, p.allow, p.reason.as_deref())?;
        ctx.after_commit(deliver);
        Ok(Empty {})
    });
}

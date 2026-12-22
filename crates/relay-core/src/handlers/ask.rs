//! `ask.*` (D171). The files are `crate::asks`.

use crate::asks;
use crate::engine::{Ctx, Engine, IntoBus, Unlocked};
use crate::sessions;
use relay_bus::error::BusError;
use relay_bus::ops::ask::*;
use relay_bus::types::{Id, Session};
use rusqlite::{params, Connection, OptionalExtension, Row};
use serde_json::json;
use std::path::{Path, PathBuf};

/// Questions one session may have open: past this the person's list is one agent's.
const OPEN_MAX: i64 = 12;
const TITLE_MAX: usize = 300;
const TEXT_MAX: usize = 4000;

pub fn register(e: &mut Engine) {
    e.register::<Question>(|ctx: &mut Ctx, p| {
        let options = p.options.unwrap_or_default();
        if !options.is_empty() && !(2..=6).contains(&options.len()) {
            return Err(BusError::invalid("ask.options", "give two to six options, or none for yes or no"));
        }
        let options = options.iter().map(|o| words("an option", o, TITLE_MAX)).collect::<Result<Vec<_>, _>>()?;
        let asked = New { kind: Kind::Question, title: words("question", &p.question, TITLE_MAX)?, detail: detail(p.detail)?, options, clips: Vec::new(), dir: None };
        create(ctx, asked)
    });

    // The clip is read by ffprobe, copied and pictured with the store released.
    e.register_staged::<Review, Staged>(
        |ctx, p| stage(ctx, &[(p.path.clone(), None)]),
        |ctx: &mut Ctx, p, staged| {
            let name = Path::new(&p.path).file_stem().map(|n| n.to_string_lossy().into_owned()).unwrap_or_default();
            let (title, under) = review_words(p.title, p.question, p.detail, name);
            let title = words("title", &title, TITLE_MAX)?;
            let detail = detail(under)?;
            staged.keep(ctx, |clips, dir| New { kind: Kind::Review, title, detail, options: Vec::new(), clips, dir: Some(dir) })
        },
    );
    e.register_staged::<Pick, Staged>(
        |ctx, p| {
            if !(2..=6).contains(&p.versions.len()) {
                return Err(BusError::invalid("ask.versions", "give two to six versions to choose from"));
            }
            let staged = stage(ctx, &p.versions.iter().map(|v| (v.path.clone(), v.label.clone())).collect::<Vec<_>>())?;
            if staged.clips.iter().any(|c| c.media != staged.clips[0].media) {
                return Err(BusError::invalid("ask.versions", "the versions must be of one kind: all videos, all pictures or all sounds"));
            }
            Ok(staged)
        },
        |ctx: &mut Ctx, p, staged| {
            let title = words("question", &p.question, TITLE_MAX)?;
            let detail = detail(p.detail)?;
            staged.keep(ctx, |clips, dir| New { kind: Kind::Pick, title, detail, options: Vec::new(), clips, dir: Some(dir) })
        },
    );

    e.register_unlocked::<Get>(|ctx, p| {
        let session = ctx.actor_session_id();
        let agent = ctx.actor.is_agent();
        ctx.read(|conn| {
            let (ask, _, _) = by_id(conn, p.ask_id)?;
            confine(conn, session, agent, ask.project_id)?;
            Ok(ask)
        })
    });
    e.register_unlocked::<List>(|ctx, p| {
        let session = ctx.actor_session_id();
        let agent = ctx.actor.is_agent();
        let asks = ctx.read(|conn| {
            let project = match own_project(conn, session, agent)? {
                Some(own) if p.project_id.is_some_and(|asked| asked != own) => return Err(BusError::not_own("project")),
                Some(own) => Some(own),
                None => p.project_id,
            };
            let mut stmt = conn.prepare_cached(
                "SELECT * FROM asks WHERE (?1 IS NULL OR project_id=?1) AND (?2 IS NULL OR session=?2) AND (?3=0 OR state='open')
                 ORDER BY id DESC LIMIT ?4+0",
            ).bus()?;
            let limit = p.limit.unwrap_or(50).clamp(1, 200);
            let rows = stmt.query_map(params![project, p.session, p.open_only.unwrap_or(true), limit], row).bus()?.collect::<rusqlite::Result<Vec<_>>>().bus()?;
            Ok(rows)
        })?;
        Ok(ListOut { asks: asks.into_iter().map(|(ask, _, _)| ask).collect() })
    });

    e.register::<Withdraw>(|ctx: &mut Ctx, p| {
        let (ask, session_id, _) = by_id(ctx.tx(), p.ask_id)?;
        let person = !ctx.actor.is_agent();
        if !person && ctx.actor_session_id() != Some(session_id) {
            return Err(BusError::not_own("question"));
        }
        open(&ask)?;
        ctx.set_project(ask.project_id);
        ctx.tx().execute("UPDATE asks SET state='withdrawn', answered_at=?1 WHERE id=?2", params![ctx.now, ask.id]).bus()?;
        let ask = changed(ctx, ask.id)?;
        read_notice(ctx, ask.id)?;
        let id = ask.id;
        ctx.after_commit(move |engine| crate::split::unasked(&engine, id));
        if person {
            let text = format!("[Relay] The person closed \"{}\" (ask {}) without an answer. Go on as you judge best; do not take it as a yes.", ask.title, ask.id);
            tell(ctx, &ask, session_id, text);
        }
        Ok(ask)
    });

    // The notes' pictures are cut with the store released, each answer's in a folder of its own;
    // the answer is then one write.
    e.register_staged::<AnswerOp, Answering>(
        |ctx, p| {
            let (ask, _, dir) = ctx.read(|conn| by_id(conn, p.ask_id))?;
            open(&ask)?;
            answer(ctx.engine(), &ask, dir.as_deref(), p)
        },
        |ctx: &mut Ctx, p, answering| {
            let (ask, session_id, _) = by_id(ctx.tx(), p.ask_id)?;
            open(&ask)?;
            let answer = &answering.answer;
            ctx.set_project(ask.project_id);
            ctx.tx().execute("UPDATE asks SET state='answered', answer=?1, answered_at=?2 WHERE id=?3",
                params![serde_json::to_string(answer).bus()?, ctx.now, ask.id]).bus()?;
            read_notice(ctx, ask.id)?;
            let ask = changed(ctx, ask.id)?;
            ctx.emit("ask.answered", json!({"ask_id": ask.id, "session": ask.session, "project_id": ask.project_id}));
            let kept = ask.clone();
            if crate::split::asked(ctx.engine(), ask.id) {
                // A yes starts the parts' chats: the one that asked has nothing to do on it.
                if answer.choice != Some(1) {
                    tell(ctx, &ask, session_id, asks::told(&ask, answer));
                }
                ctx.after_commit(move |engine| crate::split::answered(&engine, &kept));
            } else {
                tell(ctx, &ask, session_id, asks::told(&ask, answer));
                // What it says of what they like outlives the ask, for the chats after this one.
                ctx.after_commit(move |engine| crate::past::answered(&engine, &kept));
            }
            answering.keep();
            Ok(ask)
        },
    );

    e.register_unlocked::<Waiting>(|ctx, _| ctx.read(|conn| {
        let asks = conn.prepare_cached("SELECT * FROM asks WHERE state='open' ORDER BY id LIMIT 200").bus()?
            .query_map([], row).bus()?.collect::<rusqlite::Result<Vec<_>>>().bus()?;
        let mut holds = conn.prepare_cached("SELECT * FROM holds WHERE state='open' ORDER BY created_at, id LIMIT 200").bus()?
            .query_map([], crate::guardrail::hold_row).bus()?.collect::<rusqlite::Result<Vec<_>>>().bus()?;
        for hold in &mut holds {
            crate::handlers::guardrail::elide_hold(hold, &mut Vec::new());
        }
        let terminals = conn.prepare_cached("SELECT name, project_id, updated_at FROM sessions WHERE state='blocked' AND provider!='shell' ORDER BY updated_at").bus()?
            .query_map([], |r| Ok(Terminal { session: r.get(0)?, project_id: r.get(1)?, since: r.get(2)? })).bus()?
            .collect::<rusqlite::Result<Vec<_>>>().bus()?;
        Ok(WaitingOut { asks: asks.into_iter().map(|(ask, _, _)| ask).collect(), holds, terminals })
    }));
}

/// Files taken in for a question not written yet. Dropped without [`Staged::keep`], they go.
struct Staged {
    clips: Vec<Clip>,
    dir: PathBuf,
}

impl Drop for Staged {
    fn drop(&mut self) {
        if !self.dir.as_os_str().is_empty() {
            let _ = std::fs::remove_dir_all(&self.dir);
        }
    }
}

impl Staged {
    fn keep(mut self, ctx: &mut Ctx, new: impl FnOnce(Vec<Clip>, String) -> New) -> Result<Ask, BusError> {
        let name = self.dir.file_name().map(|n| n.to_string_lossy().into_owned()).unwrap_or_default();
        let ask = create(ctx, new(std::mem::take(&mut self.clips), name))?;
        self.dir = PathBuf::new();
        Ok(ask)
    }
}

fn stage(ctx: &mut Unlocked, files: &[(String, Option<String>)]) -> Result<Staged, BusError> {
    let session = ctx.actor_session_id().ok_or_else(|| BusError::actor("only an agent's session asks the person"))?;
    let worktree = ctx.read(|conn| {
        let row = sessions::by_id(conn, session)?.ok_or_else(|| BusError::internal("bound session vanished"))?;
        room(conn, session)?;
        Ok(row.session.worktree)
    })?;
    let mut staged = Staged { clips: Vec::new(), dir: asks::dir(ctx.engine(), &uuid::Uuid::new_v4().to_string()) };
    for (n, (path, label)) in files.iter().enumerate() {
        let label = label.as_deref().map(|l| words("a label", l, 120)).transpose()?;
        // An agent's relative path is from its own checkout.
        let path = Path::new(&worktree).join(path);
        let path = std::fs::canonicalize(&path).map_err(|e| BusError::not_found("ask.file", format!("{}: {e}", path.display())))?;
        staged.clips.push(asks::take(ctx.engine(), &path, label, &staged.dir, n + 1)?);
    }
    Ok(staged)
}

/// An answer whose notes are pictured, not written yet. Dropped without [`Answering::keep`], its
/// pictures go: two answers to one question each picture theirs in a folder of their own, and
/// the one refused takes nothing of the other's.
struct Answering {
    answer: Answer,
    /// Where its pictures are; empty when it has none.
    dir: PathBuf,
}

impl Drop for Answering {
    fn drop(&mut self) {
        if !self.dir.as_os_str().is_empty() {
            let _ = std::fs::remove_dir_all(&self.dir);
        }
    }
}

impl Answering {
    fn keep(mut self) {
        self.dir = PathBuf::new();
    }
}

struct New {
    kind: Kind,
    title: String,
    detail: Option<String>,
    options: Vec<String>,
    clips: Vec<Clip>,
    dir: Option<String>,
}

/// `text` trimmed, or why it will not do.
fn words(what: &str, text: &str, most: usize) -> Result<String, BusError> {
    let text = text.trim();
    if text.is_empty() || text.len() > most {
        return Err(BusError::invalid("ask.text", format!("{what} must have words, at most {most} bytes of them")));
    }
    Ok(text.to_string())
}

/// A review's title and what is said under it, as a question and a pick say theirs: the question
/// is the title and the detail goes under it. With a title of its own, the question goes under
/// it, before the detail; with neither, the file's `name` is the title.
fn review_words(title: Option<String>, question: Option<String>, detail: Option<String>, name: String) -> (String, Option<String>) {
    let said = |text: Option<String>| text.filter(|text| !text.trim().is_empty());
    match (said(title), said(question), said(detail)) {
        (Some(title), question, detail) => {
            let under: Vec<String> = [question, detail].into_iter().flatten().collect();
            (title, (!under.is_empty()).then(|| under.join("\n\n")))
        }
        (None, Some(question), detail) => (question, detail),
        (None, None, detail) => (name, detail),
    }
}

fn detail(text: Option<String>) -> Result<Option<String>, BusError> {
    text.filter(|t| !t.trim().is_empty()).map(|t| words("detail", &t, TEXT_MAX)).transpose()
}

fn room(conn: &Connection, session: Id) -> Result<(), BusError> {
    let open: i64 = conn.prepare_cached("SELECT COUNT(*) FROM asks WHERE session_id=?1 AND state='open'").bus()?.query_row([session], |r| r.get(0)).bus()?;
    if open >= OPEN_MAX {
        return Err(BusError::conflict("ask.too_many", format!("{open} of your questions still wait for the person"))
            .with_hint("wait for answers, or take back what you no longer need with ask.withdraw"));
    }
    Ok(())
}

fn create(ctx: &mut Ctx, new: New) -> Result<Ask, BusError> {
    let session = bound(ctx)?;
    room(ctx.tx(), session.id)?;
    ctx.set_project(session.project_id);
    ctx.tx().execute(
        "INSERT INTO asks(project_id, session_id, session, kind, title, detail, options, clips, dir, created_at) VALUES (?1,?2,?3,?4,?5,?6,?7,?8,?9,?10)",
        params![session.project_id, session.id, session.name, kind_str(new.kind), new.title, new.detail,
            serde_json::to_string(&new.options).bus()?, serde_json::to_string(&new.clips).bus()?, new.dir, ctx.now],
    ).bus()?;
    let id = ctx.tx().last_insert_rowid();
    let heading = match new.kind {
        Kind::Question => format!("{} asks", session.name),
        Kind::Review => format!("{} sent {}", session.name, match new.clips[0].media { Media::Video => "a clip", Media::Picture => "a picture", Media::Sound => "a sound" }),
        Kind::Pick => format!("{} asks you to pick one", session.name),
    };
    let body = match &new.detail {
        Some(detail) => format!("{}{} {detail}", new.title, if new.title.ends_with(['.', '?', '!']) { "" } else { "." }),
        None => new.title.clone(),
    };
    let link = json!({"op": "ask.get", "payload": {"ask_id": id, "session": session.name}});
    ctx.tx().execute(
        "INSERT INTO notifications(project_id,category,title,body,link,read,created_at) VALUES (?1,'agent_blocked',?2,?3,?4,0,?5)",
        params![session.project_id, heading, body, link.to_string(), ctx.now],
    ).bus()?;
    let notice = ctx.tx().last_insert_rowid();
    ctx.emit("notify.new", json!({"notification_id": notice, "project_id": session.project_id, "category": "agent_blocked", "title": heading, "body": body, "link": link}));
    changed(ctx, id)
}

fn bound(ctx: &Ctx) -> Result<Session, BusError> {
    let id = ctx.actor_session_id().ok_or_else(|| BusError::actor("only an agent's session asks the person"))?;
    Ok(sessions::by_id(ctx.tx(), id)?.ok_or_else(|| BusError::internal("bound session vanished"))?.session)
}

/// The question as it now is, told to everyone who shows it.
fn changed(ctx: &mut Ctx, id: Id) -> Result<Ask, BusError> {
    let (ask, _, _) = by_id(ctx.tx(), id)?;
    ctx.emit("ask.changed", json!({"ask_id": ask.id, "session": ask.session, "project_id": ask.project_id, "state": ask.state}));
    Ok(ask)
}

/// The open questions of `session`, taken back with it: it closed.
pub(crate) fn withdraw_all(ctx: &mut Ctx, session: Id) -> Result<(), BusError> {
    let open: Vec<Id> = {
        let mut stmt = ctx.tx().prepare_cached("SELECT id FROM asks WHERE session_id=?1 AND state='open'").bus()?;
        let ids = stmt.query_map([session], |r| r.get(0)).bus()?.collect::<rusqlite::Result<_>>().bus()?;
        ids
    };
    open.into_iter().try_for_each(|id| take_back(ctx, id))
}

/// An open question is withdrawn, and nobody is told.
pub(crate) fn take_back(ctx: &mut Ctx, id: Id) -> Result<(), BusError> {
    let taken = ctx.tx().execute("UPDATE asks SET state='withdrawn', answered_at=?1 WHERE id=?2 AND state='open'", params![ctx.now, id]).bus()?;
    if taken > 0 {
        changed(ctx, id)?;
        read_notice(ctx, id)?;
    }
    Ok(())
}

/// A question of Relay's own for the chat that calls, with its answers to choose from.
pub(crate) fn ask_for(ctx: &mut Ctx, title: String, detail: String, options: Vec<String>) -> Result<Ask, BusError> {
    create(ctx, New { kind: Kind::Question, title, detail: Some(detail), options, clips: Vec::new(), dir: None })
}

/// Its notification has done its work.
fn read_notice(ctx: &mut Ctx, id: Id) -> Result<(), BusError> {
    let read = ctx.tx().execute(
        "UPDATE notifications SET read=1 WHERE read=0 AND category='agent_blocked' AND json_extract(link,'$.op')='ask.get' AND json_extract(link,'$.payload.ask_id')=?1", [id],
    ).bus()?;
    if read > 0 {
        ctx.emit("notify.changed", json!({"ask_id": id, "read": true}));
    }
    Ok(())
}

fn tell(ctx: &mut Ctx, ask: &Ask, session_id: Id, text: String) {
    let (project, session) = (ask.project_id, ask.session.clone());
    ctx.after_commit(move |engine| asks::tell(&engine, project, session_id, session, text));
}

fn open(ask: &Ask) -> Result<(), BusError> {
    match ask.state {
        State::Open => Ok(()),
        State::Answered => Err(BusError::conflict("ask.answered", format!("ask {} has its answer", ask.id))),
        State::Withdrawn => Err(BusError::conflict("ask.withdrawn", format!("ask {} was taken back", ask.id))),
    }
}

/// The answer as it is kept, its notes pictured; or why it does not answer this question.
fn answer(engine: &Engine, ask: &Ask, dir: Option<&str>, p: &AnswerIn) -> Result<Answering, BusError> {
    let invalid = |why: &str| Err(BusError::invalid("ask.answer", why));
    let names: Vec<String> = match ask.kind {
        Kind::Question => ask.options.clone(),
        Kind::Pick => ask.clips.iter().enumerate().map(|(n, c)| c.label.clone().unwrap_or_else(|| format!("number {}", n + 1))).collect(),
        Kind::Review => Vec::new(),
    };
    let chosen = match p.choice {
        None => None,
        Some(n) => match (n as usize).checked_sub(1).and_then(|n| names.get(n)) {
            Some(name) => Some(name.clone()),
            None => return invalid("choice is the number of one of its options or versions, from 1"),
        },
    };
    let note = detail(p.note.clone())?;
    match ask.kind {
        // Words alone will do: "neither, do this" is an answer.
        Kind::Question if chosen.is_none() && note.is_none() && (p.yes.is_none() || !names.is_empty()) => return invalid("say yes: true or false, choose one of its options, or write a note"),
        Kind::Pick if chosen.is_none() && p.yes != Some(false) => return invalid("choose a version, or yes: false for none of them"),
        Kind::Review if p.yes != Some(true) && p.notes.is_empty() && note.is_none() => return invalid("leave a note, or yes: true for a clip that looks good"),
        _ => {}
    }
    if ask.kind != Kind::Review && !p.notes.is_empty() {
        return invalid("notes are for a clip to review");
    }
    if p.notes.len() > asks::NOTES_MAX {
        return invalid("at most 60 notes");
    }
    for n in &p.notes {
        let points = n.strokes.iter().map(Vec::len).sum::<usize>();
        let finite = n.strokes.iter().flatten().chain(&n.spot).flatten().all(|v| v.is_finite() && (-1.0..=2.0).contains(v));
        if n.text.len() > TEXT_MAX || points > 20_000 || !finite || n.at_ms.is_some_and(|at| !at.is_finite()) {
            return invalid("a note is at most 4000 bytes of words and 20000 points, placed as shares of the picture");
        }
        if n.text.trim().is_empty() && points == 0 && n.spot.is_none() {
            return invalid("a note needs words or a mark");
        }
    }
    let mut notes = p.notes.clone();
    notes.sort_by(|a, b| a.at_ms.unwrap_or(-1.0).total_cmp(&b.at_ms.unwrap_or(-1.0)));
    let (notes, pictured) = match (ask.clips.first(), dir) {
        (Some(clip), Some(dir)) if !notes.is_empty() => {
            let pictured = asks::dir(engine, dir).join(format!("answer-{}", uuid::Uuid::new_v4().simple()));
            (asks::notes(engine, clip, &pictured, &notes), pictured)
        }
        _ => (Vec::new(), PathBuf::new()),
    };
    let answer = Answer { yes: p.yes.filter(|_| chosen.is_none()), choice: p.choice, chosen, note, notes };
    Ok(Answering { answer, dir: pictured })
}

fn kind_str(kind: Kind) -> &'static str {
    match kind {
        Kind::Question => "question",
        Kind::Review => "review",
        Kind::Pick => "pick",
    }
}

type Stored = (Ask, Id, Option<String>);

fn row(r: &Row) -> rusqlite::Result<Stored> {
    let json = |name: &str| r.get::<_, Option<String>>(name);
    let read = |name: &str| -> rusqlite::Result<serde_json::Value> { Ok(json(name)?.and_then(|v| serde_json::from_str(&v).ok()).unwrap_or_default()) };
    let ask = Ask {
        id: r.get("id")?,
        project_id: r.get("project_id")?,
        session: r.get("session")?,
        kind: match r.get::<_, String>("kind")?.as_str() { "review" => Kind::Review, "pick" => Kind::Pick, _ => Kind::Question },
        title: r.get("title")?,
        detail: r.get("detail")?,
        options: serde_json::from_value(read("options")?).unwrap_or_default(),
        clips: serde_json::from_value(read("clips")?).unwrap_or_default(),
        state: match r.get::<_, String>("state")?.as_str() { "answered" => State::Answered, "withdrawn" => State::Withdrawn, _ => State::Open },
        answer: serde_json::from_value(read("answer")?).ok(),
        created_at: r.get("created_at")?,
        answered_at: r.get("answered_at")?,
    };
    Ok((ask, r.get("session_id")?, r.get("dir")?))
}

/// Every ask the person answered that is still held.
pub(crate) fn answered_asks(engine: &Engine) -> Vec<Ask> {
    engine.read_store("ask.answered", |conn| conn.prepare_cached("SELECT * FROM asks WHERE state='answered'").bus()?
        .query_map([], row).bus()?.map(|row| row.map(|(ask, _, _)| ask)).collect::<rusqlite::Result<Vec<_>>>().bus()).unwrap_or_default()
}

fn by_id(conn: &Connection, id: Id) -> Result<Stored, BusError> {
    conn.prepare_cached("SELECT * FROM asks WHERE id=?1").bus()?.query_row([id], row).optional().bus()?
        .ok_or_else(|| BusError::not_found("ask.not_found", format!("no ask {id}")))
}

/// The one project an agent sees, or `None` for the person.
fn own_project(conn: &Connection, session: Option<Id>, agent: bool) -> Result<Option<Id>, BusError> {
    match session {
        Some(id) => Ok(Some(sessions::by_id(conn, id)?.ok_or_else(|| BusError::actor("bound session vanished"))?.session.project_id)),
        None if agent => Err(BusError::actor("agent actor is not bound to a live session")),
        None => Ok(None),
    }
}

fn confine(conn: &Connection, session: Option<Id>, agent: bool, project: Id) -> Result<(), BusError> {
    match own_project(conn, session, agent)? {
        Some(own) if own != project => Err(BusError::not_own("project")),
        _ => Ok(()),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A review keeps all an agent says, as a question and a pick do: the question is its title
    /// and the detail goes under it, not the file's name over the question with the detail lost.
    #[test]
    fn a_review_keeps_its_question_and_its_detail() {
        let s = |text: &str| Some(text.to_string());
        let name = || "take_03".to_string();
        assert_eq!(review_words(None, s("Is the hand right?"), s("Frames 20-40, the left hand."), name()),
            ("Is the hand right?".to_string(), s("Frames 20-40, the left hand.")));
        assert_eq!(review_words(s("Opening shot"), s("Is the hand right?"), s("The left one."), name()),
            ("Opening shot".to_string(), s("Is the hand right?\n\nThe left one.")));
        assert_eq!(review_words(s("Opening shot"), None, None, name()), ("Opening shot".to_string(), None));
        assert_eq!(review_words(s(" "), s(""), s("Only this."), name()), ("take_03".to_string(), s("Only this.")));
    }

    /// Two answers to one question, made at once, each picture their notes in a folder of their
    /// own: the one refused takes its own away, and none of the other's.
    #[test]
    fn two_answers_at_once_keep_their_pictures_apart() {
        let engine = Engine::new(crate::Instance::Test, crate::Store::open_memory().unwrap());
        let ask: Ask = serde_json::from_value(json!({
            "id": 1, "project_id": 1, "session": "calm-otter", "kind": "review", "title": "The splash screen", "detail": null, "options": [],
            "clips": [{"path": "/nowhere/splash.png", "source": "splash.png", "label": null, "media": "picture", "width": 64, "height": 64, "seconds": 0.0, "fps": 0.0, "poster": null}],
            "state": "open", "answer": null, "created_at": "2026-12-18T00:00:00Z", "answered_at": null,
        })).unwrap();
        let p: AnswerIn = serde_json::from_value(json!({"ask_id": 1, "notes": [{"text": "too dark", "at_ms": null, "spot": null}]})).unwrap();
        let name = format!("test-{}", uuid::Uuid::new_v4().simple());
        let (first, second) = (answer(&engine, &ask, Some(&name), &p).unwrap(), answer(&engine, &ask, Some(&name), &p).unwrap());
        let (kept, refused) = (first.dir.clone(), second.dir.clone());
        assert!(kept != refused && kept.is_dir() && refused.is_dir(), "{kept:?} {refused:?}");
        assert_eq!(first.answer.notes[0].text, "too dark");
        drop(second);
        first.keep();
        assert!(kept.is_dir() && !refused.exists());
        std::fs::remove_dir_all(asks::dir(&engine, &name)).unwrap();
    }
}

//! Chats: an agent session run as a stream (docs/V5.md; the ops are `relay_bus::ops::chat`).
//!
//! A chat's agent is Claude Code started as `-p` with JSON lines both ways, in the session's
//! checkout and with the session's own launch: its hooks, its token, Relay's tools. The engine
//! holds its pipes where a terminal session has a PTY. Every line it writes is read into
//! [`relay_chat::Event`]s, and each event is stored in `chats.db` before anybody is told of it
//! (`chat.event`), so what a window showed is what the file holds, wherever the engine stops.
//!
//! `chats.db` sits beside the store behind its own mutex, as `threads.db` does: nothing here
//! takes the store's lock while holding it, and reading a chat never waits on a request.
//!
//! What ends, and how the chat says so:
//!
//! - a turn: Claude's `result` (`done`). Asks nobody answered are answered no.
//! - the agent: it left by itself (`ended` `exited`; the session reads `exited` too), Relay
//!   closed it for a park or a close (`closed`), or Relay stopped (`restart`). An engine that
//!   was killed says `restart` for it when it next opens the file ([`Store::settle`]). One that
//!   left for another model or effort (`chat.model`) says nothing: the next message resumes it.

use crate::engine::Engine;
use relay_bus::ops::chat::{About, ChatView};
use relay_bus::types::{Id, Provider, Session, SessionState};
use relay_bus::BusError;
use relay_chat::{Event, Parent, Reader, Who};
use rusqlite::{params, Connection, OptionalExtension};
use serde_json::{json, Value};
use std::collections::HashMap;
use std::io::{BufRead, BufReader, Read, Seek, SeekFrom, Write};
use std::path::Path;
use std::process::{ChildStdin, Command, Stdio};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Arc, Mutex, MutexGuard, OnceLock, Weak};
use std::time::Duration;
use uuid::Uuid;

/// What makes Claude Code a stream: lines of JSON both ways, each block as it is written, and
/// its asks sent to whoever runs it instead of refused.
const STREAM_ARGS: [&str; 9] = [
    "-p", "--input-format", "stream-json", "--output-format", "stream-json", "--verbose",
    "--include-partial-messages", "--permission-prompt-tool", "stdio",
];
/// The longest message a chat takes, in characters.
pub const MAX_TEXT: usize = 400_000;
/// About how many bytes of events one `chat.get` answers with.
pub const GET_BUDGET: usize = 1024 * 1024;
/// How long a stopped turn has to end before its agent is closed.
const STOP_GRACE: Duration = Duration::from_secs(5);
/// How long a closed agent has to leave before it is killed.
const CLOSE_GRACE: Duration = Duration::from_secs(3);
const UNANSWERED: &str = "The turn ended before it was answered";
/// Why a chat's agent ended when the engine stopped under it.
const RESTART: &str = "restart";
/// Why a chat's agent left for another model or effort (`chat.model`): said nowhere, since the
/// chat goes on with the next message.
const SWITCH: &str = "switch";

const SCHEMA: &str = "
CREATE TABLE chat (
    session_id INTEGER PRIMARY KEY,
    title TEXT NOT NULL DEFAULT '',
    created_at TEXT NOT NULL,
    updated_at TEXT NOT NULL,
    last_seq INTEGER NOT NULL DEFAULT 0,
    preview TEXT,
    live INTEGER NOT NULL DEFAULT 0,
    log_ref TEXT,
    log_bytes INTEGER NOT NULL DEFAULT 0
);
CREATE TABLE event (
    session_id INTEGER NOT NULL REFERENCES chat(session_id) ON DELETE CASCADE,
    seq INTEGER NOT NULL,
    partial INTEGER NOT NULL DEFAULT 0,
    parent TEXT,
    at TEXT NOT NULL,
    body TEXT NOT NULL,
    PRIMARY KEY (session_id, seq)
) WITHOUT ROWID;
CREATE TABLE ask (
    session_id INTEGER NOT NULL REFERENCES chat(session_id) ON DELETE CASCADE,
    id TEXT NOT NULL,
    source TEXT NOT NULL,
    PRIMARY KEY (session_id, id)
) WITHOUT ROWID;
";

/// `chats.db`: each chat's events in order.
pub struct Store {
    conn: Connection,
}

/// What `chats.db` holds of one chat, beside its events.
#[derive(Debug, Clone, Default)]
pub struct Kept {
    pub title: String,
    pub updated_at: String,
    pub last_seq: i64,
    pub preview: Option<String>,
    pub asks: u32,
    /// The provider log read into it, and how far.
    log_ref: Option<String>,
    log_bytes: u64,
}

/// A page of events as they are kept, and whether the chat has more on either side of it.
#[derive(Default)]
pub struct Page {
    /// Each event's number, and where its moment and its JSON end in `text`. One text for all
    /// of them: a page is thousands.
    events: Vec<(i64, usize, usize)>,
    text: String,
    newest_first: bool,
    pub earlier: bool,
    pub later: bool,
}

/// An event as it is kept.
pub struct Stored<'a> {
    pub seq: i64,
    pub at: &'a str,
    /// Its JSON.
    pub body: &'a str,
}

impl Stored<'_> {
    pub fn event(&self) -> Value {
        serde_json::from_str(self.body).unwrap_or(Value::Null)
    }
}

const KEPT_COLUMNS: &str = "c.session_id, c.title, c.updated_at, MAX(c.last_seq, COALESCE((SELECT MAX(e.seq) FROM event e WHERE e.session_id = c.session_id), 0)), c.preview, c.log_ref, c.log_bytes,
    (SELECT COUNT(*) FROM ask a WHERE a.session_id = c.session_id)";

fn kept(row: &rusqlite::Row) -> rusqlite::Result<(Id, Kept)> {
    Ok((row.get(0)?, Kept {
        title: row.get(1)?, updated_at: row.get(2)?, last_seq: row.get(3)?, preview: row.get(4)?,
        log_ref: row.get(5)?, log_bytes: row.get::<_, i64>(6)?.max(0) as u64, asks: row.get(7)?,
    }))
}

/// `event` as it is kept: as JSON, a key in it blanked.
fn body_of(event: &Event) -> rusqlite::Result<String> {
    let body = serde_json::to_string(event).map_err(|e| rusqlite::Error::ToSqlConversionFailure(Box::new(e)))?;
    Ok(match crate::redact::text(&body) {
        std::borrow::Cow::Owned(blanked) => blanked,
        std::borrow::Cow::Borrowed(_) => body,
    })
}

/// The first line of `text`, cut for a list.
fn first_line(text: &str, max: usize) -> Option<String> {
    let line = text.lines().map(str::trim).find(|l| !l.is_empty())?;
    let (mut cut, longer) = relay_chat::cut(line, max);
    if longer {
        cut.push('…');
    }
    Some(cut)
}

impl Store {
    pub fn open(path: &Path) -> rusqlite::Result<Self> {
        let conn = Connection::open(path)?;
        conn.pragma_update(None, "journal_mode", "WAL")?;
        // A commit reaches the file's log without a sync: an engine that is killed loses
        // nothing, and a delta costs a write, not a flush of the disk.
        conn.pragma_update(None, "synchronous", "NORMAL")?;
        crate::private::private_db(path);
        Self::migrate(conn)
    }

    pub fn open_in_memory() -> rusqlite::Result<Self> {
        Self::migrate(Connection::open_in_memory()?)
    }

    fn migrate(conn: Connection) -> rusqlite::Result<Self> {
        conn.pragma_update(None, "foreign_keys", "ON")?;
        let version: i64 = conn.pragma_query_value(None, "user_version", |row| row.get(0))?;
        if version == 0 {
            conn.execute_batch(SCHEMA)?;
        } else if version < 2 {
            // The partial events had an index of their own, one more page written for each; they
            // are found by their numbers ([`Store::prune`]).
            conn.execute_batch("DROP INDEX IF EXISTS event_partial")?;
        }
        if version < 2 {
            conn.pragma_update(None, "user_version", 2)?;
        }
        let store = Store { conn };
        store.settle(&crate::time::now())?;
        Ok(store)
    }

    /// Chats whose agent ran when the engine last stopped without saying so: the agent went with
    /// it. Each says `restart`, and what its agent asked is answered no.
    fn settle(&self, now: &str) -> rusqlite::Result<()> {
        let cut: Vec<Id> = self.conn.prepare("SELECT session_id FROM chat WHERE live = 1")?.query_map([], |r| r.get(0))?.collect::<Result<_, _>>()?;
        for id in cut {
            for ask in self.asks(id, "agent")? {
                self.answer(id, &ask, false, Some(UNANSWERED), now)?;
            }
            self.append(id, &Event::Ended { why: RESTART.into(), detail: None }, now)?;
            self.set_live(id, false)?;
        }
        Ok(())
    }

    pub fn kept(&self, id: Id) -> rusqlite::Result<Option<Kept>> {
        self.conn.prepare_cached(&format!("SELECT {KEPT_COLUMNS} FROM chat c WHERE c.session_id = ?1"))?.query_row([id], kept).optional().map(|k| k.map(|(_, k)| k))
    }

    /// The finished events of a chat after `after`, as stored, oldest first: `(seq, at, body)`.
    pub fn finished(&self, id: Id, after: i64) -> rusqlite::Result<Vec<(i64, String, String)>> {
        self.conn.prepare_cached("SELECT seq, at, body FROM event WHERE session_id = ?1 AND seq > ?2 AND partial = 0 ORDER BY seq")?
            .query_map(params![id, after], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?)))?.collect()
    }

    pub fn all(&self) -> rusqlite::Result<HashMap<Id, Kept>> {
        self.conn.prepare_cached(&format!("SELECT {KEPT_COLUMNS} FROM chat c"))?.query_map([], kept)?.collect()
    }

    /// Make the chat's row if it has none.
    pub fn ensure(&self, id: Id, now: &str) -> rusqlite::Result<()> {
        self.conn.prepare_cached("INSERT OR IGNORE INTO chat (session_id, created_at, updated_at) VALUES (?1, ?2, ?2)")?.execute(params![id, now])?;
        Ok(())
    }

    /// Store `event` as the chat's next; its number.
    pub fn append(&self, id: Id, event: &Event, at: &str) -> rusqlite::Result<i64> {
        let body = body_of(event)?;
        let tx = self.conn.unchecked_transaction()?;
        let seq = self.append_body(id, event, &body, at)?;
        tx.commit()?;
        Ok(seq)
    }

    /// Store `events` as the chat's next, in one write: each one's number and its text as kept.
    /// `prune`: the last of them is a finished block, and takes the place of its parent's
    /// partial events from that number on.
    fn append_all(&self, id: Id, events: &[Event], at: &str, prune: Option<i64>) -> rusqlite::Result<Vec<(i64, String)>> {
        // A piece by itself is one row written, which needs no transaction around it.
        if let ([event], None) = (events, prune) {
            if event.partial() {
                let body = body_of(event)?;
                return Ok(vec![(self.append_body(id, event, &body, at)?, body)]);
            }
        }
        let bodies = events.iter().map(body_of).collect::<rusqlite::Result<Vec<_>>>()?;
        let tx = self.conn.unchecked_transaction()?;
        let mut stored = Vec::with_capacity(events.len());
        for (event, body) in events.iter().zip(bodies) {
            stored.push((self.append_body(id, event, &body, at)?, body));
        }
        if let (Some(from), Some(event), Some((seq, _))) = (prune, events.last(), stored.last()) {
            self.prune(id, event.parent(), from, *seq)?;
        }
        tx.commit()?;
        Ok(stored)
    }

    fn append_body(&self, id: Id, event: &Event, body: &str, at: &str) -> rusqlite::Result<i64> {
        // A partial event writes its own row and no other: one page where the chat's row and it
        // were three. The number after the last is the greater of the two's.
        let last = || -> rusqlite::Result<Option<i64>> {
            self.conn.prepare_cached("SELECT MAX(c.last_seq, COALESCE((SELECT MAX(e.seq) FROM event e WHERE e.session_id = c.session_id), 0)) FROM chat c WHERE c.session_id = ?1")?
                .query_row([id], |r| r.get(0)).optional()
        };
        let seq = 1 + match last()? {
            Some(last) => last,
            None => {
                self.ensure(id, at)?;
                last()?.ok_or(rusqlite::Error::QueryReturnedNoRows)?
            }
        };
        if !event.partial() {
            self.conn.prepare_cached("UPDATE chat SET last_seq = ?2, updated_at = ?3 WHERE session_id = ?1")?.execute(params![id, seq, at])?;
        }
        self.conn
            .prepare_cached("INSERT INTO event (session_id, seq, partial, parent, at, body) VALUES (?1, ?2, ?3, ?4, ?5, ?6)")?
            .execute(params![id, seq, event.partial(), event.parent(), at, body])?;
        // The list shows the last words, and names the chat by its first.
        match event {
            Event::User { text, from: Who::Person, pictures, .. } => {
                // Pictures sent with no words are what the message was.
                let words = match (text.trim().is_empty(), pictures.len()) {
                    (false, _) | (true, 0) => text.clone(),
                    (true, 1) => "A picture".to_string(),
                    (true, n) => format!("{n} pictures"),
                };
                self.conn.prepare_cached("UPDATE chat SET preview = ?2, title = CASE WHEN title = '' THEN ?3 ELSE title END WHERE session_id = ?1")?
                    .execute(params![id, first_line(&words, 120), crate::threads::title_from(&words)])?;
            }
            Event::Text { parent: None, text } => {
                self.conn.prepare_cached("UPDATE chat SET preview = ?2 WHERE session_id = ?1")?.execute(params![id, first_line(text, 120)])?;
            }
            _ => {}
        }
        Ok(seq)
    }

    /// Drop the partial events of `parent` from `from` up to `before`: a finished block took
    /// their place.
    pub fn prune(&self, id: Id, parent: Option<&str>, from: i64, before: i64) -> rusqlite::Result<usize> {
        self.conn
            .prepare_cached("DELETE FROM event WHERE session_id = ?1 AND partial = 1 AND seq >= ?2 AND seq < ?3 AND parent IS ?4")?
            .execute(params![id, from, before, parent])
    }

    /// Events read from a provider's log, each with its own time, and how far the log was read;
    /// `read` is how far the chat had it read when this reading began. Another reading that
    /// came first (the chat opened while a message is written to it) leaves this one out:
    /// stored twice, the history would be there twice for good. False when it was left out.
    pub fn import(&self, id: Id, events: &[(String, Event)], log_ref: &str, read: (Option<&str>, u64), log_bytes: u64, now: &str) -> rusqlite::Result<bool> {
        let tx = self.conn.unchecked_transaction()?;
        let kept = self.kept(id)?;
        if kept.as_ref().map_or((None, 0), |kept| (kept.log_ref.as_deref(), kept.log_bytes)) != read {
            return Ok(false);
        }
        self.ensure(id, now)?;
        for (at, event) in events {
            self.append_body(id, event, &body_of(event)?, at)?;
        }
        // A log holds no turn's end: what it read ran in a terminal, and no agent runs for the
        // chat now ([`sync`]). Read as a turn under way, the chat said "Working" for good.
        if let Some((at, _)) = events.last().filter(|(_, last)| !last.ends_turn()) {
            let closed = Event::Ended { why: "closed".into(), detail: None };
            self.append_body(id, &closed, &body_of(&closed)?, at)?;
        }
        self.set_log(id, log_ref, log_bytes)?;
        tx.commit()?;
        Ok(true)
    }

    /// Name a chat: its first words no longer do.
    pub fn rename(&self, id: Id, title: &str, now: &str) -> rusqlite::Result<()> {
        self.ensure(id, now)?;
        self.conn.prepare_cached("UPDATE chat SET title = ?2 WHERE session_id = ?1")?.execute(params![id, title])?;
        Ok(())
    }

    pub fn set_log(&self, id: Id, log_ref: &str, log_bytes: u64) -> rusqlite::Result<()> {
        self.conn.prepare_cached("UPDATE chat SET log_ref = ?2, log_bytes = ?3 WHERE session_id = ?1")?.execute(params![id, log_ref, log_bytes as i64])?;
        Ok(())
    }

    pub fn set_live(&self, id: Id, live: bool) -> rusqlite::Result<()> {
        self.conn.prepare_cached("UPDATE chat SET live = ?2 WHERE session_id = ?1")?.execute(params![id, live])?;
        Ok(())
    }

    /// An ask waits; false when it already did.
    pub fn ask(&self, id: Id, ask: &str, source: &str) -> rusqlite::Result<bool> {
        Ok(self.conn.prepare_cached("INSERT OR IGNORE INTO ask (session_id, id, source) VALUES (?1, ?2, ?3)")?.execute(params![id, ask, source])? > 0)
    }

    /// The asks of `source` still waiting in a chat.
    pub fn asks(&self, id: Id, source: &str) -> rusqlite::Result<Vec<String>> {
        self.conn.prepare_cached("SELECT id FROM ask WHERE session_id = ?1 AND source = ?2")?.query_map(params![id, source], |r| r.get(0))?.collect()
    }

    /// The chat an ask waits in.
    pub fn asked_in(&self, ask: &str) -> rusqlite::Result<Option<Id>> {
        self.conn.prepare_cached("SELECT session_id FROM ask WHERE id = ?1")?.query_row([ask], |r| r.get(0)).optional()
    }

    /// Answer a waiting ask and store the answer; its number, `None` when no such ask waits.
    pub fn answer(&self, id: Id, ask: &str, allow: bool, reason: Option<&str>, at: &str) -> rusqlite::Result<Option<i64>> {
        let tx = self.conn.unchecked_transaction()?;
        if self.conn.prepare_cached("DELETE FROM ask WHERE session_id = ?1 AND id = ?2")?.execute(params![id, ask])? == 0 {
            return Ok(None);
        }
        let event = Event::Answered { id: ask.to_string(), allow, reason: reason.map(str::to_string) };
        let body = serde_json::to_string(&event).map_err(|e| rusqlite::Error::ToSqlConversionFailure(Box::new(e)))?;
        let seq = self.append_body(id, &event, &body, at)?;
        tx.commit()?;
        Ok(Some(seq))
    }

    /// One page of a chat's events, oldest first: the newest that fit `budget` bytes, or with
    /// `after` the oldest after it.
    pub fn page(&self, id: Id, after: Option<i64>, before: Option<i64>, budget: usize) -> rusqlite::Result<Page> {
        let (lo, hi) = (after.unwrap_or(0), before.unwrap_or(i64::MAX));
        let mut out = Page::default();
        let newest_first = after.is_none();
        // From the cursor on, so a reader that keeps the last number never skips one; without
        // one, back from the newest.
        let mut stmt = self.conn.prepare_cached(if newest_first {
            "SELECT seq, at, body FROM event WHERE session_id = ?1 AND seq > ?2 AND seq < ?3 ORDER BY seq DESC"
        } else {
            "SELECT seq, at, body FROM event WHERE session_id = ?1 AND seq > ?2 AND seq < ?3 ORDER BY seq"
        })?;
        let mut rows = stmt.query(params![id, lo, hi])?;
        let mut used = 0;
        while let Some(row) = rows.next()? {
            let (at, body) = (row.get_ref(1)?.as_str()?, row.get_ref(2)?.as_str()?);
            used += body.len() + 64;
            if used > budget && !out.events.is_empty() {
                (out.earlier, out.later) = (newest_first, !newest_first);
                break;
            }
            out.text.push_str(at);
            let at = out.text.len();
            out.text.push_str(body);
            out.events.push((row.get(0)?, at, out.text.len()));
        }
        out.newest_first = newest_first;
        Ok(out)
    }

}

impl Page {
    /// Its events, oldest first.
    pub fn events(&self) -> impl Iterator<Item = Stored<'_>> {
        let last = self.events.len();
        (0..last).map(move |n| if self.newest_first { last - 1 - n } else { n }).map(|n| {
            let (seq, at, body) = self.events[n];
            let from = n.checked_sub(1).map_or(0, |before| self.events[before].2);
            Stored { seq, at: &self.text[from..at], body: &self.text[at..body] }
        })
    }

    /// `chat.get`'s result: what `relay_bus::ops::chat::GetOut` would be, each event put in as
    /// the text it is kept as.
    pub fn answer(&self, chat: &ChatView) -> serde_json::Result<String> {
        let mut out = Vec::with_capacity(self.text.len() + self.events.len() * 48 + 2048);
        out.extend_from_slice(br#"{"chat":"#);
        serde_json::to_writer(&mut out, chat)?;
        out.extend_from_slice(br#","events":["#);
        for (at, event) in self.events().enumerate() {
            let _ = write!(out, r#"{}{{"seq":{},"at":"#, if at > 0 { "," } else { "" }, event.seq);
            serde_json::to_writer(&mut out, event.at)?;
            out.extend_from_slice(br#","event":"#);
            // Written by [`body_of`], so an object; anything else is no event.
            let whole = event.body.starts_with('{') && event.body.ends_with('}');
            out.extend_from_slice(if whole { event.body.as_bytes() } else { b"null" });
            out.push(b'}');
        }
        let _ = write!(out, r#"],"earlier":{},"later":{}}}"#, self.earlier, self.later);
        String::from_utf8(out).map_err(serde::de::Error::custom)
    }
}

impl Store {
    /// Forget a chat and its events.
    pub fn delete(&self, id: Id) -> rusqlite::Result<()> {
        self.conn.prepare_cached("DELETE FROM chat WHERE session_id = ?1")?.execute([id])?;
        Ok(())
    }
}

/// One running agent.
pub(crate) struct Agent {
    session_id: Id,
    name: String,
    project_id: Id,
    worktree: String,
    pid: u32,
    /// Which start this is: one that was replaced cannot end its successor.
    serial: u64,
    /// The session's launch counter at this start, as a PTY's.
    epoch: u64,
    /// The request that started it, for the audit row its exit writes.
    req_id: Uuid,
    /// Written with nothing else locked: an agent that stops reading must hold up nobody.
    stdin: Mutex<ChildStdin>,
    turn: Mutex<Turn>,
    /// Why Relay closed it; unset while it runs, and when it leaves by itself.
    closing: Mutex<Option<&'static str>>,
    gone: AtomicBool,
    /// It runs on a model of this PC.
    local: Option<local::Local>,
}

impl Agent {
    /// Whether `piece` says nothing but its own words: the turn it is of is under way, or it is a
    /// helper's.
    fn goes_on(&self, piece: &Event) -> bool {
        piece.parent().is_some() || lock(&self.turn).working
    }
}

#[derive(Default)]
struct Turn {
    working: bool,
    /// Per agent (the chat's own, or a helper by its call), the first partial event no finished
    /// block has taken the place of.
    partial_from: HashMap<Parent, i64>,
    /// What Claude asked and waits on: its request's id and the input it asked about.
    asks: HashMap<String, Value>,
    /// How many stops it was sent; a watchdog that finds another count leaves it alone.
    stops: u64,
    /// The person stopped this turn: said once in the chat, however often they press.
    stopping: bool,
    /// The person's rules changed since this agent was last told them: what they are now, to
    /// hand over with the person's next message. Empty text is "none is on".
    rules: Option<String>,
    /// What Relay last told this agent, and when: a notice that is both mailed and typed (a
    /// turn that ended, an answer) is said once.
    told: std::collections::VecDeque<(std::time::Instant, String)>,
    /// Its temporary folder is over its limit and it was told so (`chat_tmp`).
    tmp_over: bool,
    /// Its model or effort changed during this turn: it leaves when the turn is over ([`switched`]).
    switch: bool,
}

#[path = "chat_local.rs"]
pub(crate) mod local;
#[path = "chat_checkout.rs"]
pub(crate) mod checkout;

/// The engine's chats: the file, opened on first use, and the agents running now.
#[derive(Default)]
pub struct Hub {
    db: Mutex<Option<Store>>,
    live: Mutex<HashMap<Id, Arc<Agent>>>,
    /// The chats that wait for a model on this PC to load, or for their agent to start on it.
    loading: Mutex<HashMap<Id, local::Loading>>,
    /// The chats whose checkout is being made, and what waits for it.
    making: Mutex<HashMap<Id, checkout::Making>>,
    /// What each chat took, as far as it was last counted: the number of the last event in it.
    tallies: Mutex<HashMap<Id, (i64, relay_chat::Tally)>>,
    serial: AtomicU64,
    watching: OnceLock<()>,
}

fn lock<T>(m: &Mutex<T>) -> MutexGuard<'_, T> {
    m.lock().unwrap_or_else(|p| p.into_inner())
}

fn sql(e: rusqlite::Error) -> BusError {
    BusError::internal(format!("chats.db: {e}"))
}

/// Runs `f` on `chats.db`, opening it beside the store on first use (in memory when the store
/// is, as in tests).
/// What a chat took (`chat.tally`). Counted once and kept: asking again reads only the events
/// since, so a tab that asks every few seconds does not parse a long chat each time. The chats'
/// file is held for the read alone, never for the parsing.
pub fn tally(engine: &Engine, id: Id) -> Result<relay_chat::Tally, BusError> {
    let (mut seq, mut tally) = lock(&engine.chats.tallies).get(&id).cloned().unwrap_or_default();
    let news = with_db(engine, |db| db.finished(id, seq))?;
    if news.is_empty() {
        return Ok(tally);
    }
    for (number, at, body) in &news {
        if let Ok(event) = serde_json::from_str(body) {
            tally.apply(at, &event);
        }
        seq = *number;
    }
    // Two askers at once count the same events: the one further along stays.
    let mut kept = lock(&engine.chats.tallies);
    if kept.get(&id).is_none_or(|(known, _)| *known < seq) {
        kept.insert(id, (seq, tally.clone()));
    }
    Ok(tally)
}

pub fn with_db<T>(engine: &Engine, f: impl FnOnce(&Store) -> rusqlite::Result<T>) -> Result<T, BusError> {
    let mut slot = lock(&engine.chats.db);
    if slot.is_none() {
        let store = engine.store.path();
        let opened = if store == Path::new(":memory:") { Store::open_in_memory() } else { Store::open(&store.with_file_name("chats.db")) };
        *slot = Some(opened.map_err(sql)?);
    }
    f(slot.as_ref().expect("opened above")).map_err(sql)
}

fn agent(engine: &Engine, session_id: Id) -> Option<Arc<Agent>> {
    lock(&engine.chats.live).get(&session_id).cloned()
}

/// Whether an agent runs for the session as a chat.
pub fn is_live(engine: &Engine, session_id: Id) -> bool {
    lock(&engine.chats.live).contains_key(&session_id)
}

/// Each chat agent's process and its session's name, for the socket door: its tree speaks as
/// the session and never as the person (`peer::identify`).
pub(crate) fn pids(engine: &Engine) -> Vec<(u32, String)> {
    // One on a local model speaks as a thread's agent instead (`local::pids`).
    lock(&engine.chats.live).values().filter(|a| a.local.is_none()).map(|a| (a.pid, a.name.clone())).collect()
}

/// The process of the session's agent, when it runs as a chat.
pub(crate) fn pid(engine: &Engine, session_id: Id) -> Option<u32> {
    agent(engine, session_id).map(|agent| agent.pid)
}

/// Each chat agent's session and process.
pub(crate) fn agent_pids(engine: &Engine) -> Vec<(Id, u32)> {
    lock(&engine.chats.live).values().map(|a| (a.session_id, a.pid)).collect()
}

/// Store `event` and tell whoever listens; its number. Stored first: nobody is shown what the
/// file does not hold.
fn record(engine: &Engine, session_id: Id, name: &str, event: &Event) -> Option<i64> {
    record_all(engine, session_id, name, std::slice::from_ref(event), None).pop()
}

/// [`record`] for events that came together, in one write: their numbers, none when they could
/// not be stored. `prune` as in [`Store::append_all`].
fn record_all(engine: &Engine, session_id: Id, name: &str, events: &[Event], prune: Option<i64>) -> Vec<i64> {
    if events.is_empty() {
        return Vec::new();
    }
    let at = crate::time::now();
    // Told while the file is held, so events are told in the order of their numbers: a window
    // takes a number lower than the last it was told as one it already has.
    let stored = with_db(engine, |db| {
        let stored = db.append_all(session_id, events, &at, prune)?;
        for (seq, body) in &stored {
            told(engine, session_id, name, *seq, &at, body);
        }
        Ok(stored)
    });
    match stored {
        Ok(stored) => stored.into_iter().map(|(seq, _)| seq).collect(),
        Err(e) => {
            tracing::warn!(session = name, "storing a chat event failed: {}", e.message);
            Vec::new()
        }
    }
}

/// `body` is the event as stored: a key in it is blanked in what is sent too.
fn told(engine: &Engine, session_id: Id, name: &str, seq: i64, at: &str, body: &str) {
    let name = Value::from(name);
    engine.emit_line("chat.event", at, &format!(r#"{{"session":{name},"session_id":{session_id},"seq":{seq},"at":"{at}","event":{body}}}"#));
}

/// The session `id` as the store has it now.
fn session_of(engine: &Engine, id: Id) -> Option<Session> {
    engine.read_store("chat.view", |conn| crate::sessions::by_id(conn, id)).ok().flatten().map(|row| row.session)
}

/// The person named the chat of `session`: how it reads now. Its `chat.changed` is the
/// caller's to send once its request has committed ([`emit_changed`] reads the store).
pub(crate) fn rename(engine: &Engine, session: &Session, title: &str) -> Result<ChatView, BusError> {
    with_db(engine, |db| db.rename(session.id, title, &crate::time::now()))?;
    let kept = with_db(engine, |db| db.kept(session.id))?;
    Ok(view(engine, session, kept.as_ref()))
}

pub(crate) fn emit_changed(engine: &Engine, session_id: Id) {
    if let Some(session) = session_of(engine, session_id) {
        let kept = with_db(engine, |db| db.kept(session_id)).ok().flatten();
        engine.emit_system("chat.changed", json!({"chat": view(engine, &session, kept.as_ref())}));
    }
}

/// A session as a chat: what `chats.db` holds of it, and whether an agent runs.
pub fn view(engine: &Engine, session: &Session, kept: Option<&Kept>) -> ChatView {
    // Looked at before the agent: one just started for words that wait has none of them yet, and it
    // reads as working before they stop waiting (`local::deliver`). The other way round, the chat
    // read as done for the moment between.
    let loading = local::loading(engine, session.id) || checkout::waiting(engine, session.id);
    let state = match agent(engine, session.id) {
        _ if loading => "working",
        Some(agent) if lock(&agent.turn).working => "working",
        Some(_) => "idle",
        None if engine.pty(session.id).is_some_and(|pty| !pty.exited()) => "terminal",
        None if session.spawned_at.is_none() && kept.is_none_or(|k| k.last_seq == 0) => "new",
        None => "asleep",
    };
    let title = kept.map(|k| k.title.clone()).filter(|t| !t.is_empty())
        .or_else(|| session.intent.clone().filter(|i| !i.trim().is_empty()))
        // Nothing was said in it yet: its session's name is Relay's, not a title. One that ran
        // in a terminal is known by that name until its log is read.
        .unwrap_or_else(|| if state == "new" { "New chat".to_string() } else { session.name.clone() });
    ChatView {
        session: session.name.clone(), session_id: session.id, project_id: session.project_id, title, state: state.into(),
        model: session.model.clone(), effort: session.effort.clone(), branch: session.branch.clone(), worktree: session.worktree.clone(),
        last_seq: kept.map_or(0, |k| k.last_seq), preview: kept.and_then(|k| k.preview.clone()), asks: kept.map_or(0, |k| k.asks),
        updated_at: kept.map(|k| k.updated_at.clone()).filter(|_| kept.is_some_and(|k| k.last_seq > 0)).unwrap_or_else(|| session.updated_at.clone()),
        started_at: session.created_at.clone(),
    }
}

/// Whether a session can be a chat: an agent Claude runs, not closed.
pub fn is_chat(session: &Session) -> bool {
    session.provider == Provider::Claude && session.state != SessionState::Closed
}

/// The line Claude reads a message from.
fn user_line(text: &str) -> String {
    let mut line = json!({"type": "user", "message": {"role": "user", "content": text}}).to_string();
    line.push('\n');
    line
}

fn write_line(agent: &Agent, line: &str) -> std::io::Result<()> {
    let mut stdin = lock(&agent.stdin);
    stdin.write_all(line.as_bytes()).and_then(|()| stdin.flush())
}

/// Write `text` into the session's running chat: stored now, and handed to the agent by the
/// returned step, to run once nothing is locked. `None` when no agent runs for it.
pub(crate) fn say(engine: &Engine, session_id: Id, text: &str, from: Who) -> Option<(i64, impl FnOnce(Arc<Engine>) + Send + 'static)> {
    say_with(engine, session_id, text, from, None, None, Vec::new())
}

/// What an agent reads of a message: the words, then, as Relay's own, what they are about and
/// where the pictures sent with them are.
pub(crate) fn as_told(text: &str, about: Option<&About>, pictures: &[String]) -> String {
    let mut told = text.to_string();
    if let Some(about) = about {
        told.push_str(&format!("\n\n[Relay: {}]", about.told.trim()));
    }
    match pictures {
        [] => {}
        [one] => told.push_str(&format!("\n\n[Relay: the person sent a picture with this. Look at it before you answer: {one}]")),
        many => told.push_str(&format!("\n\n[Relay: the person sent {} pictures with this. Look at each before you answer:\n{}]", many.len(), many.join("\n"))),
    }
    told.trim_start().to_string()
}

/// The most pictures one message carries, and the largest of them.
pub const MAX_PICTURES: usize = 8;
const MAX_PICTURE: u64 = 20 << 20;

/// What kind of picture a file is, by its first bytes: the kinds Claude reads.
fn picture_kind(head: &[u8]) -> Option<&'static str> {
    match head {
        [0x89, b'P', b'N', b'G', ..] => Some("png"),
        [0xFF, 0xD8, 0xFF, ..] => Some("jpg"),
        [b'G', b'I', b'F', b'8', ..] => Some("gif"),
        [b'R', b'I', b'F', b'F', _, _, _, _, b'W', b'E', b'B', b'P', ..] => Some("webp"),
        _ => None,
    }
}

/// Copies the pictures a message carries into the chat's own folder, where its agent may read
/// them and from where they go when the chat is closed: their paths there. It reads and writes
/// the disk: never with the store held.
pub(crate) fn keep_pictures(engine: &Engine, session: &str, pictures: &[String]) -> Result<Vec<String>, BusError> {
    use std::os::unix::fs::DirBuilderExt;
    if pictures.is_empty() {
        return Ok(Vec::new());
    }
    let refuse = |why: String| BusError::invalid("chat.pictures", why);
    if pictures.len() > MAX_PICTURES {
        return Err(refuse(format!("a message carries at most {MAX_PICTURES} pictures")));
    }
    let dir = engine.chat_tmp().join(session).join("pictures");
    let failed = |what: &Path, error: std::io::Error| BusError::unavailable("chat.pictures", format!("{} was not kept: {error}", what.display()));
    std::fs::DirBuilder::new().recursive(true).mode(0o700).create(&dir).map_err(|error| failed(&dir, error))?;
    let stamp = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |now| now.as_millis());
    let mut kept = Vec::new();
    for (n, sent) in pictures.iter().enumerate() {
        let from = Path::new(sent);
        let name = from.file_name().map_or_else(|| sent.clone(), |name| name.to_string_lossy().into_owned());
        let meta = std::fs::metadata(from).ok().filter(|meta| meta.is_file()).ok_or_else(|| refuse(format!("{name} is not a file this PC can read")))?;
        // One already kept: the same picture sent again.
        if from.parent() == Some(dir.as_path()) {
            kept.push(sent.clone());
            continue;
        }
        if meta.len() > MAX_PICTURE {
            return Err(refuse(format!("{name} is over 20 MiB")));
        }
        let mut head = [0u8; 12];
        let read = std::fs::File::open(from).and_then(|mut file| file.read(&mut head)).map_err(|error| failed(from, error))?;
        let kind = picture_kind(&head[..read]).ok_or_else(|| refuse(format!("{name} is not a PNG, JPEG, GIF or WebP picture")))?;
        let to = dir.join(format!("{stamp}-{n}.{kind}"));
        std::fs::copy(from, &to).map_err(|error| failed(from, error))?;
        kept.push(to.to_string_lossy().into_owned());
    }
    Ok(kept)
}

/// [`say`], with words of Relay's own after the person's (`also`: mail that waited for the
/// agent to start; `about`: what the words are about, a layer picked on a design). The chat
/// keeps what the person wrote, with `about`'s few words over it and the `pictures` sent with
/// it ([`keep_pictures`]); the agent reads all of it.
pub(crate) fn say_with(engine: &Engine, session_id: Id, text: &str, from: Who, also: Option<String>, about: Option<&About>, pictures: Vec<String>) -> Option<(i64, impl FnOnce(Arc<Engine>) + Send + 'static)> {
    let agent = agent(engine, session_id)?;
    let told = as_told(text, about, &pictures);
    let seq = record(engine, session_id, &agent.name, &Event::User { text: text.to_string(), from, about: about.map(|about| about.label.trim().to_string()), pictures })?;
    let text = told.as_str();
    let (started, rules) = {
        let mut turn = lock(&agent.turn);
        // Rules that changed ride on the person's own words, not on Relay's.
        let rules = if from == Who::Person { turn.rules.take() } else { None };
        (!std::mem::replace(&mut turn.working, true), rules)
    };
    // A local model hears how its proposals were answered before the person's words.
    let (mut whole, heard) = match &agent.local {
        Some(local) => {
            let (content, answers) = local.turn(engine, text);
            (content, Some(answers))
        }
        None => (text.to_string(), None),
    };
    match rules {
        Some(rules) if rules.is_empty() => whole.push_str("\n\n[Relay: the person switched their rules off since you were last told them. None is on now.]"),
        Some(rules) => whole.push_str(&format!("\n\n[Relay: the person's rules changed since you were last told them. They are now:\n\n{}]", rules.trim_end())),
        None => {}
    }
    if let Some(also) = also {
        whole.push_str(&format!("\n\n[Relay: {}]", also.trim_end()));
    }
    let line = user_line(&whole);
    Some((seq, move |engine: Arc<Engine>| {
        if started {
            emit_changed(&engine, session_id);
        }
        match write_line(&agent, &line) {
            Ok(()) => {
                if let Some(answers) = heard {
                    crate::threads::proposals::told(&engine, &answers);
                    crate::local_models::touch(&engine);
                }
            }
            // Its reader says the rest when the pipe closes; this says the words went nowhere.
            Err(e) => {
                record(&engine, session_id, &agent.name, &Event::Note { kind: "error".into(), text: format!("The agent did not take the message: {e}") });
            }
        }
    }))
}

/// The projects that have a chat's agent running now.
pub(crate) fn live_projects(engine: &Engine) -> Vec<Id> {
    let mut projects: Vec<Id> = lock(&engine.chats.live).values().map(|agent| agent.project_id).collect();
    projects.sort_unstable();
    projects.dedup();
    projects
}

/// The person's rules for `project` changed: each chat running there is handed `rules` (what
/// they are now, empty when none is on) with the person's next message.
pub(crate) fn rules_changed(engine: &Engine, project: Id, rules: String) {
    for agent in lock(&engine.chats.live).values().filter(|agent| agent.project_id == project) {
        lock(&agent.turn).rules = Some(rules.clone());
    }
}

/// Start a turn in an idle chat with Relay's own words (mail, a wake), as [`Engine::wake`] types
/// them into a terminal. False when no agent runs for the session or it is mid-turn.
pub(crate) fn wake(engine: &Engine, session_id: Id, text: &str) -> bool {
    tell(engine, session_id, text, false, true)
}

/// How long two of Relay's notices that start alike count as one.
const SAID_ONCE: std::time::Duration = std::time::Duration::from_secs(10);

/// What makes two notices the same one: their first words, without Relay's own prefix. The
/// mailed and the typed form of a notice differ further in (a turn's number).
fn notice_key(text: &str) -> String {
    let text = text.trim_start();
    let text = text.strip_prefix("Relay: ").or_else(|| text.strip_prefix("[Relay] ")).unwrap_or(text);
    let text = match text.find(" (turn ").and_then(|from| Some((from, from + text[from..].find(')')? + 1))) {
        Some((from, to)) => format!("{}{}", &text[..from], &text[to..]),
        None => text.to_string(),
    };
    text.chars().flat_map(char::to_lowercase).take(24).collect()
}

/// Relay's own words to a chat's agent. Idle, they start a turn. At work, they join the turn
/// when `at_work` (mail: the agent reads it at its next step, as it reads what the person adds),
/// and are refused otherwise. A notice of Relay's (`once`) it was told moments ago is not said
/// twice; what the person or a peer sends always is, however alike it starts. True when the
/// agent has it.
pub(crate) fn tell(engine: &Engine, session_id: Id, text: &str, at_work: bool, once: bool) -> bool {
    let Some(agent) = agent(engine, session_id) else { return false };
    {
        let mut turn = lock(&agent.turn);
        let (now, key) = (std::time::Instant::now(), notice_key(text));
        turn.told.retain(|(at, _)| now.duration_since(*at) < SAID_ONCE);
        if once && turn.told.iter().any(|(_, told)| *told == key) {
            return true;
        }
        if turn.working && !at_work {
            return false;
        }
        if once {
            turn.told.push_back((now, key));
        }
    }
    match (say(engine, session_id, text, Who::Relay), engine.arc()) {
        (Some((_, deliver)), Some(engine)) => {
            deliver(engine);
            true
        }
        _ => false,
    }
}

/// Whether the chat's temporary folder is over its limit: sets it, and answers what it was.
pub(crate) fn over_tmp(engine: &Engine, session_id: Id, over: bool) -> bool {
    agent(engine, session_id).is_some_and(|agent| std::mem::replace(&mut lock(&agent.turn).tmp_over, over))
}

/// A line of Relay's own in a chat, for the person: nothing the agent reads.
pub(crate) fn note(engine: &Engine, session_id: Id, kind: &str, text: &str) {
    if let Some(agent) = agent(engine, session_id) {
        record(engine, session_id, &agent.name, &Event::Note { kind: kind.into(), text: text.into() });
    }
}

/// Mail for a chat is handed to it, not kept for it to list: a chat has no mailbox to read.
/// Each chat whose agent runs gets the message now and the message is marked read; one whose
/// agent does not run gets it with the person's next words ([`waiting_mail`]).
fn mail_arrived(engine: &Arc<Engine>, mail: &Value) {
    let (Some(id), Some(project), Some(from), Some(to), Some(text)) =
        (mail["id"].as_i64(), mail["project_id"].as_i64(), mail["from"].as_str(), mail["to"].as_str(), mail["text"].as_str()) else { return };
    let to: Vec<Arc<Agent>> = lock(&engine.chats.live).values()
        .filter(|agent| agent.project_id == project && agent.name != from && (to == "*" || agent.name == to))
        .cloned().collect();
    for agent in to {
        // Marked read before it is handed, and handed only by whoever marked it: a `chat.write`
        // in between hands the waiting mail with the person's words, and it must not come twice.
        let mark = |read: bool| {
            let name = agent.name.clone();
            engine.system_write("mailbox.ack", None, Some(project), Some(agent.session_id), json!({"message_id": id}), |tx, now| {
                let changed = if read {
                    tx.execute("UPDATE message_recipients SET acked_at = ?1 WHERE message_id = ?2 AND session_id = ?3 AND acked_at IS NULL", rusqlite::params![now, id, agent.session_id])
                } else {
                    tx.execute("UPDATE message_recipients SET acked_at = NULL WHERE message_id = ?1 AND session_id = ?2", rusqlite::params![id, agent.session_id])
                }.map_err(crate::engine::internal)?;
                let acked = read.then_some(now);
                Ok((changed > 0, if changed > 0 { vec![("mailbox.changed".to_string(), json!({"project_id": project, "message_id": id, "session": name, "acked_at": acked}))] } else { Vec::new() }))
            })
        };
        match mark(true) {
            Ok(true) => {}
            Ok(false) => continue,
            Err(error) => {
                tracing::warn!(message = id, %error, "mail for a chat could not be marked read");
                continue;
            }
        }
        // Its agent left meanwhile: the mail waits for the next words written to it.
        if !tell(engine, agent.session_id, &mail_line(from, text), true, from == "system") {
            if let Err(error) = mark(false) {
                tracing::warn!(message = id, %error, "mail a chat was not handed stays read");
            }
        }
    }
}

/// A message as a chat's agent reads it.
fn mail_line(from: &str, text: &str) -> String {
    match from {
        "system" => text.to_string(),
        "user" => format!("The person sent you this: {text}"),
        peer => format!("{peer} wrote: {text}"),
    }
}

/// The most waiting messages handed with the person's words; older ones are counted instead.
const WAITING_MAIL: usize = 20;
/// Mail older than this many days is not handed as news, however long it waited: counted.
const WAITING_MAIL_DAYS: f64 = 3.0;

/// The mail that waited for this chat's agent: what to hand it with the person's words, and
/// the ids of every message it waited on, all marked read now, so that nothing comes twice.
/// Handed, oldest first: the newest [`WAITING_MAIL`] of the messages of the last
/// [`WAITING_MAIL_DAYS`] days. Not handed: news about the session itself ("calm-otter
/// finished: …" is what it said), and news of other sessions from before it last wrote, which
/// it was told while it ran. Older mail is counted, with the op that lists it.
pub(crate) fn waiting_mail(tx: &rusqlite::Transaction, session_id: Id, now: &str) -> Result<(Option<String>, Vec<Id>), BusError> {
    struct Waiting { id: Id, from: String, text: String, old_news: bool, stale: bool }
    let waiting: Vec<Waiting> = {
        let mut read = tx.prepare_cached(
            "SELECT m.id, m.from_session, m.text,
                    m.from_session = 'system' AND m.to_spec = '*' AND (substr(m.text, 1, length(s.name) + 1) = s.name || ' '
                      OR julianday(m.sent_at) < julianday(COALESCE(s.last_output_at, s.created_at))),
                    julianday(?2) - julianday(m.sent_at) > ?3
             FROM message_recipients r JOIN messages m ON m.id = r.message_id JOIN sessions s ON s.id = r.session_id
             WHERE r.session_id = ?1 AND r.acked_at IS NULL ORDER BY m.id").map_err(crate::engine::internal)?;
        let rows = read.query_map(rusqlite::params![session_id, now, WAITING_MAIL_DAYS], |r| Ok(Waiting {
            id: r.get(0)?, from: r.get(1)?, text: r.get(2)?, old_news: r.get(3)?, stale: r.get(4)?,
        })).map_err(crate::engine::internal)?.collect::<rusqlite::Result<_>>().map_err(crate::engine::internal)?;
        rows
    };
    let Some(last) = waiting.last() else { return Ok((None, Vec::new())) };
    tx.execute("UPDATE message_recipients SET acked_at = ?1 WHERE session_id = ?2 AND acked_at IS NULL AND message_id <= ?3",
        rusqlite::params![now, session_id, last.id]).map_err(crate::engine::internal)?;
    let ids = waiting.iter().map(|m| m.id).collect();
    let fresh: Vec<&Waiting> = waiting.iter().filter(|m| !m.old_news && !m.stale).collect();
    let handed = &fresh[fresh.len().saturating_sub(WAITING_MAIL)..];
    // Old news is dropped unsaid; mail a peer or the person wrote is counted.
    let unsaid = waiting.iter().filter(|m| !m.old_news && m.from != "system" && !handed.iter().any(|h| h.id == m.id)).count();
    if handed.is_empty() && unsaid == 0 {
        return Ok((None, ids));
    }
    let mut lines: Vec<String> = handed.iter().map(|m| format!("- {}", mail_line(&m.from, &m.text))).collect();
    if unsaid > 0 {
        let (project, name): (Id, String) = tx.prepare_cached("SELECT project_id, name FROM sessions WHERE id = ?1").map_err(crate::engine::internal)?
            .query_row([session_id], |r| Ok((r.get(0)?, r.get(1)?))).map_err(crate::engine::internal)?;
        lines.push(format!("- {unsaid} older {} marked read unshown: `$RELAY_BIN q mailbox.list '{{\"project_id\":{project},\"session\":\"{name}\"}}'` lists them",
            if unsaid == 1 { "message was" } else { "messages were" }));
    }
    let heading = match handed.len() {
        0 => "mail came while you were away".to_string(),
        1 => "one message came while you were away".to_string(),
        n => format!("{n} messages came while you were away"),
    };
    Ok((Some(format!("{heading}:\n{}", lines.join("\n"))), ids))
}

/// Start the session's agent as a stream from its prepared launch; its pid. The caller holds
/// the session's row and records the start in it.
pub(crate) fn spawn(engine: &Arc<Engine>, session: &Session, spec: crate::pty::SpawnSpec, req_id: Uuid) -> Result<u32, BusError> {
    if !spec.cwd.is_dir() {
        return Err(BusError::conflict("session.worktree_missing", format!("working directory {} is gone", spec.cwd.display())));
    }
    let failed = |what: &str| BusError::unavailable("session.spawn_failed", what.to_string());
    // Claude Code may have been updated since its models were read: a `stat` says.
    if session.provider == Provider::Claude {
        crate::provider_models::check(engine, Path::new(&spec.cmd));
    }
    let mut cmd = Command::new(&spec.cmd);
    cmd.args(STREAM_ARGS).args(&spec.args).current_dir(&spec.cwd).stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::piped());
    for name in &spec.env_remove {
        cmd.env_remove(name);
    }
    cmd.envs(spec.env.iter().map(|(k, v)| (k.as_str(), v.as_str())));
    #[cfg(unix)]
    {
        use std::os::unix::process::CommandExt;
        // Its own group, so a close reaches its tools and its MCP servers too.
        cmd.process_group(0);
    }
    let mut child = cmd.spawn().map_err(|e| failed(&format!("spawning {}: {e}", spec.cmd)))?;
    let (Some(stdin), Some(stdout), Some(mut stderr)) = (child.stdin.take(), child.stdout.take(), child.stderr.take()) else {
        let _ = child.kill();
        return Err(failed("could not open the agent's pipes"));
    };
    let pid = child.id();
    let started = Arc::new(Agent {
        session_id: session.id, name: session.name.clone(), project_id: session.project_id, worktree: session.worktree.clone(), pid,
        serial: engine.chats.serial.fetch_add(1, Ordering::Relaxed) + 1, epoch: spec.epoch, req_id,
        stdin: Mutex::new(stdin), turn: Mutex::default(), closing: Mutex::new(None), gone: AtomicBool::new(false),
        local: local::starting(engine, session.id),
    });
    // Known to the socket door before it can ask for anything: its MCP server connects at once.
    if let Some(replaced) = lock(&engine.chats.live).insert(session.id, started.clone()) {
        shut(&replaced, "closed");
    }
    let now = crate::time::now();
    if let Err(e) = with_db(engine, |db| db.ensure(session.id, &now).and_then(|()| db.set_live(session.id, true))) {
        tracing::warn!(session = %session.name, "marking a chat live failed: {}", e.message);
    }

    let tail = Arc::new(Mutex::new(String::new()));
    let tail_writer = tail.clone();
    let watch = |name: String, f: Box<dyn FnOnce() + Send>| std::thread::Builder::new().name(name).spawn(f).map_err(|e| failed(&format!("could not watch the agent: {e}")));
    let watched = watch(format!("chat-{}-stderr", session.id), Box::new(move || {
        let mut buf = [0u8; 4096];
        while let Ok(n) = stderr.read(&mut buf) {
            if n == 0 { break; }
            let mut t = lock(&tail_writer);
            t.push_str(&String::from_utf8_lossy(&buf[..n]));
            if t.len() > 4000 {
                let from = t.len() - 2000;
                let from = (from..t.len()).find(|i| t.is_char_boundary(*i)).unwrap_or(t.len());
                t.drain(..from);
            }
        }
    })).and_then(|_| {
        let (weak, agent) = (Arc::downgrade(engine), started.clone());
        watch(format!("chat-{}", session.id), Box::new(move || {
            let (mut reader, mut pieces) = (Reader::default(), Vec::new());
            let mut out = BufReader::with_capacity(64 * 1024, stdout);
            let mut line = String::new();
            while matches!({ line.clear(); out.read_line(&mut line) }, Ok(read) if read > 0) {
                let Some(engine) = weak.upgrade() else { break };
                if let Some(piece) = Reader::piece(&line).filter(|piece| agent.goes_on(piece)) {
                    gather(&mut pieces, piece);
                } else if let Ok(line) = serde_json::from_str::<Value>(&line) {
                    heard(&engine, &agent, &mut reader, &mut pieces, &line);
                }
                // Pieces of a reply wait for each other only while more is here to be read.
                if !pieces.is_empty() && !out.buffer().contains(&b'\n') {
                    stored(&engine, &agent, &mut pieces, None);
                }
            }
            if let Some(engine) = weak.upgrade().filter(|_| !pieces.is_empty()) {
                stored(&engine, &agent, &mut pieces, None);
            }
            let code = child.wait().ok().and_then(|status| status.code());
            agent.gone.store(true, Ordering::SeqCst);
            if let Some(engine) = weak.upgrade() {
                ended(&engine, &agent, code, &lock(&tail));
            }
        }))
    });
    if let Err(error) = watched {
        lock(&engine.chats.live).remove(&session.id);
        shut(&started, "closed");
        return Err(error);
    }
    watch_guardrails(engine);
    Ok(pid)
}

/// Takes a piece of a reply into those waiting to be stored: into the last when it goes on from
/// it, since a window draws the two as one.
fn gather(pieces: &mut Vec<Event>, event: Event) {
    match (pieces.last_mut(), &event) {
        (Some(Event::Delta { parent, index, piece, text }), Event::Delta { parent: p, index: i, piece: k, text: more }) if (&*parent, *index, *piece) == (p, *i, *k) => text.push_str(more),
        (Some(Event::Thinking { parent, tokens }), Event::Thinking { parent: p, tokens: now }) if parent == p => *tokens = *now,
        _ => pieces.push(event),
    }
}

/// Stores the pieces waiting and then `last`, in one write, and tells whoever listens; whether
/// they were stored. A finished block takes the place of its pieces: those not stored yet never are.
fn stored(engine: &Arc<Engine>, agent: &Arc<Agent>, pieces: &mut Vec<Event>, last: Option<Event>) -> bool {
    let mut events = std::mem::take(pieces);
    let mut prune = None;
    if let Some(last) = last {
        if last.finishes() {
            events.retain(|piece| piece.parent() != last.parent());
            prune = lock(&agent.turn).partial_from.remove(&last.parent().map(str::to_string));
        }
        events.push(last);
    }
    // Held while it is stored, so the stop's own line ([`shutdown`]) is the chat's last:
    // nothing else is locked under it.
    let numbers = {
        let closing = lock(&agent.closing);
        if *closing == Some(RESTART) {
            return false;
        }
        record_all(engine, agent.session_id, &agent.name, &events, prune)
    };
    let mut turn = lock(&agent.turn);
    // Not stored: the pieces the block would have replaced are still there for the next.
    if let (true, Some(from), Some(last)) = (numbers.is_empty(), prune, events.last()) {
        turn.partial_from.entry(last.parent().map(str::to_string)).or_insert(from);
    }
    for (seq, event) in numbers.iter().zip(&events) {
        if event.partial() {
            turn.partial_from.entry(event.parent().map(str::to_string)).or_insert(*seq);
        } else if event.ends_turn() {
            // What was being written when the turn was cut stays: it was on screen.
            turn.partial_from.clear();
        }
    }
    true
}

/// One line the agent wrote. The pieces of a reply gather in `pieces`, stored before anything
/// else is, or when nothing more waits to be read ([`stored`]).
fn heard(engine: &Arc<Engine>, agent: &Arc<Agent>, reader: &mut Reader, pieces: &mut Vec<Event>, line: &Value) {
    if line["type"] == "control_request" {
        let Some(id) = line["request_id"].as_str() else { return };
        if line["request"]["subtype"] == "can_use_tool" {
            lock(&agent.turn).asks.insert(id.to_string(), line["request"]["input"].clone());
        } else {
            // Something only a program built on Claude's own kit answers: said so, so it does
            // not wait for an answer that will never come.
            let refusal = json!({"type": "control_response", "response": {"subtype": "error", "request_id": id, "error": "Relay does not answer this request"}});
            let _ = write_line(agent, &format!("{refusal}\n"));
            return;
        }
    }
    if let Some(local) = &agent.local {
        local.observe(line);
    }
    for event in reader.read(line) {
        // What it writes after the engine said it stopped was shown to nobody.
        if *lock(&agent.closing) == Some(RESTART) {
            return;
        }
        // A local model's answer is checked before its turn is over; figures that do not match
        // go back to it, and the turn goes on.
        if let (Some(local), Event::Done { ok: true, tokens_out, .. }) = (&agent.local, &event) {
            if local.finished(engine, agent, *tokens_out) {
                continue;
            }
        }
        // What follows may write to the chat itself: after what came before it.
        if !event.partial() && !event.finishes() && !pieces.is_empty() && !stored(engine, agent, pieces, None) {
            return;
        }
        match &event {
            Event::Started { agent_ref, servers, .. } => {
                remember(engine, agent, agent_ref);
                // Without Relay's tools it cannot plan, ask or wait: said in the chat rather than
                // found out from what it then fails to do.
                let relay = servers.iter().find(|s| s.name == "relay").map(|s| s.status.as_str());
                if !matches!(relay, Some("connected" | "pending")) {
                    let text = format!("The agent started without Relay's tools ({}).", relay.unwrap_or("missing"));
                    record(engine, agent.session_id, &agent.name, &Event::Note { kind: "no_tools".into(), text });
                }
            }
            Event::Ask { id, .. } => {
                let _ = with_db(engine, |db| db.ask(agent.session_id, id, "agent"));
            }
            Event::Done { .. } => {
                unanswered(engine, agent);
                crate::chat_tmp::after_turn(engine, agent.session_id, &agent.name);
            }
            _ => {}
        }
        // The chat's own agent writing is a turn under way, whoever started it (a background
        // task that finished starts one too); a helper's lines say nothing about the turn.
        let own = event.parent().is_none() && (event.partial() || event.finishes());
        let (changed, leaves) = {
            let mut turn = lock(&agent.turn);
            if matches!(event, Event::Done { .. }) {
                turn.stopping = false;
                (std::mem::replace(&mut turn.working, false), std::mem::take(&mut turn.switch))
            } else {
                (own && !std::mem::replace(&mut turn.working, true), false)
            }
        };
        let asks = matches!(event, Event::Ask { .. });
        // The turn that begins with a piece is said at once, so that piece is too.
        if event.partial() && !changed {
            gather(pieces, event);
            continue;
        }
        if !stored(engine, agent, pieces, Some(event)) {
            return;
        }
        // An ask is a change too: the chat's list entry counts what waits for the person.
        if changed || asks {
            emit_changed(engine, agent.session_id);
        }
        if leaves {
            leave(engine, agent);
            return;
        }
    }
}

/// The chat's model or effort changed (`chat.model`): its agent leaves now, or once the turn
/// under way is over, and the next message resumes the conversation on the new ones (a start
/// is given the session's model and effort). Whether a turn was under way.
pub(crate) fn switched(engine: &Engine, session_id: Id) -> bool {
    let Some(agent) = agent(engine, session_id) else { return false };
    let working = {
        let mut turn = lock(&agent.turn);
        turn.switch = turn.working;
        turn.working
    };
    if !working {
        leave(engine, &agent);
    }
    working
}

/// The agent leaves for another model: it is no chat's agent from now on, its session reads
/// `exited`, as one that left by itself, so the next message resumes it, and the chat says
/// nothing of it.
fn leave(engine: &Engine, agent: &Arc<Agent>) {
    {
        let mut live = lock(&engine.chats.live);
        if !live.get(&agent.session_id).is_some_and(|a| a.serial == agent.serial) {
            return;
        }
        live.remove(&agent.session_id);
    }
    let _ = with_db(engine, |db| db.set_live(agent.session_id, false));
    shut(agent, SWITCH);
    let (sid, epoch) = (agent.session_id, agent.epoch);
    let written = engine.system_write("chat.model", Some(agent.req_id), Some(agent.project_id), Some(sid), json!({}), |tx, now| {
        let changed = tx.execute(
            "UPDATE sessions SET state='exited',pid=NULL,updated_at=?1 WHERE id=?2 AND epoch=?3 AND state IN ('spawning','running','idle','blocked')",
            params![now, sid, epoch as i64],
        ).map_err(crate::engine::internal)?;
        let mut events = Vec::new();
        if changed > 0 {
            if let Some(row) = crate::sessions::by_id(tx, sid)? {
                events.push(("session.changed".to_string(), serde_json::to_value(&row.session).unwrap_or(Value::Null)));
            }
        }
        Ok(((), events))
    });
    if let Err(e) = written {
        tracing::warn!(session = %agent.name, "a chat's agent left for another model, and its session kept its state: {}", e.message);
    }
    emit_changed(engine, sid);
}

/// Claude's own id for the conversation, kept on the session: what the next start resumes, in a
/// chat or in a terminal.
fn remember(engine: &Engine, agent: &Agent, agent_ref: &str) {
    if !crate::providers::is_provider_ref(agent_ref) {
        return;
    }
    let (sid, reference) = (agent.session_id, agent_ref.to_string());
    let written = engine.system_write("chat.started", Some(agent.req_id), Some(agent.project_id), Some(sid), json!({"provider_ref": reference}), |tx, now| {
        let changed = tx.execute(
            "UPDATE sessions SET provider_ref=?1,updated_at=?2 WHERE id=?3 AND provider_ref IS NOT ?1",
            params![reference, now, sid],
        ).map_err(crate::engine::internal)?;
        let mut events = Vec::new();
        if changed > 0 {
            if let Some(row) = crate::sessions::by_id(tx, sid)? {
                events.push(("session.changed".to_string(), serde_json::to_value(&row.session).unwrap_or(Value::Null)));
            }
        }
        Ok(((), events))
    });
    if let Err(e) = written {
        tracing::warn!(session = %agent.name, "keeping a chat's conversation id failed: {}", e.message);
    }
}

/// What Claude asked and nobody answered is answered no: its turn is over, or it is gone.
fn unanswered(engine: &Engine, agent: &Agent) {
    lock(&agent.turn).asks.clear();
    for ask in with_db(engine, |db| db.asks(agent.session_id, "agent")).unwrap_or_default() {
        answered(engine, agent.session_id, &agent.name, &ask, false, Some(UNANSWERED));
    }
}

/// Store an ask's answer and tell whoever listens; false when no such ask waits.
fn answered(engine: &Engine, session_id: Id, name: &str, ask: &str, allow: bool, reason: Option<&str>) -> bool {
    let at = crate::time::now();
    // Told while the file is held, as in [`record_all`].
    with_db(engine, |db| {
        let seq = db.answer(session_id, ask, allow, reason, &at)?;
        if let (Some(seq), Ok(body)) = (seq, body_of(&Event::Answered { id: ask.to_string(), allow, reason: reason.map(str::to_string) })) {
            told(engine, session_id, name, seq, &at, &body);
        }
        Ok(seq.is_some())
    }).unwrap_or(false)
}

/// The agent's output ended: Relay closed it, or it left by itself.
fn ended(engine: &Arc<Engine>, agent: &Arc<Agent>, code: Option<i32>, stderr: &str) {
    let ours = {
        let mut live = lock(&engine.chats.live);
        let ours = live.get(&agent.session_id).is_some_and(|a| a.serial == agent.serial);
        if ours {
            live.remove(&agent.session_id);
        }
        ours
    };
    let closing = *lock(&agent.closing);
    // An engine that is stopping said so for every chat at once ([`shutdown`]); one that left
    // for another model says nothing.
    if closing != Some(RESTART) && closing != Some(SWITCH) {
        unanswered(engine, agent);
        let detail = if closing.is_some() { None } else {
            stderr.lines().rev().find(|l| !l.trim().is_empty()).map(|l| relay_chat::cut(l.trim(), 300).0)
                .or_else(|| code.filter(|c| *c != 0).map(|c| format!("exit code {c}")))
        };
        record(engine, agent.session_id, &agent.name, &Event::Ended { why: closing.unwrap_or("exited").into(), detail });
    }
    // Its log holds everything this chat was told of: a later read of it starts after here.
    let reference = session_of(engine, agent.session_id).and_then(|s| s.provider_ref);
    let log = reference.as_deref().and_then(|r| crate::transcript::locate(Provider::Claude, r, Path::new(&agent.worktree)).map(|path| (r, path)));
    let _ = with_db(engine, |db| {
        if let Some((reference, size)) = log.and_then(|(r, path)| Some((r, std::fs::metadata(path).ok()?.len()))) {
            db.set_log(agent.session_id, reference, size)?;
        }
        if ours { db.set_live(agent.session_id, false) } else { Ok(()) }
    });
    // Left by itself: the session's row says so, as a terminal's exit does. A close, a park or
    // a shutdown wrote the row already. One whose model was unloaded is as one that left.
    if ours && (closing.is_none() || closing == Some(local::UNLOADED)) {
        crate::handlers::session::child_exited(engine, agent.req_id, agent.project_id, agent.session_id, agent.epoch, code);
    }
    if ours {
        emit_changed(engine, agent.session_id);
    }
}

/// Signal the agent's whole group: it leads its own (`process_group(0)`), so its tools and its
/// MCP servers go with it. `force` cannot be ignored.
#[cfg(unix)]
fn signal(pid: u32, force: bool) {
    if let Ok(pid) = libc::pid_t::try_from(pid) {
        unsafe {
            libc::killpg(pid, if force { libc::SIGKILL } else { libc::SIGTERM });
        }
    }
}

#[cfg(not(unix))]
fn signal(_pid: u32, _force: bool) {}

/// Tell an agent to leave, saying `why` in its chat, and make sure it does.
fn shut(agent: &Arc<Agent>, why: &'static str) {
    lock(&agent.closing).get_or_insert(why);
    signal(agent.pid, false);
    let agent = agent.clone();
    let _ = std::thread::Builder::new().name(format!("chat-{}-close", agent.session_id)).spawn(move || {
        std::thread::sleep(CLOSE_GRACE);
        if !agent.gone.load(Ordering::SeqCst) {
            signal(agent.pid, true);
        }
    });
}

/// Close the session's agent, if one runs as a chat: a park, a close, a removal. Its chat says
/// `closed`; the caller writes the session's row.
pub(crate) fn close(engine: &Engine, session_id: Id) -> bool {
    let Some(agent) = lock(&engine.chats.live).remove(&session_id) else { return false };
    let _ = with_db(engine, |db| db.set_live(session_id, false));
    shut(&agent, "closed");
    true
}

/// Whether a turn is under way in the session's chat.
pub(crate) fn working(engine: &Engine, session_id: Id) -> bool {
    local::loading(engine, session_id) || checkout::waiting(engine, session_id) || agent(engine, session_id).is_some_and(|agent| {
        let working = lock(&agent.turn).working;
        working
    })
}

/// [`close`] for a checkout about to be removed under the agent: it has `grace` to leave, is
/// killed after it, and is gone when this returns. Waits: never with the store held.
pub(crate) fn close_now(engine: &Engine, session_id: Id, grace: Duration) -> bool {
    let Some(agent) = lock(&engine.chats.live).remove(&session_id) else { return false };
    let _ = with_db(engine, |db| db.set_live(session_id, false));
    lock(&agent.closing).get_or_insert("closed");
    let gone = |within: Duration| {
        let deadline = std::time::Instant::now() + within;
        while !agent.gone.load(Ordering::SeqCst) && std::time::Instant::now() < deadline {
            std::thread::sleep(Duration::from_millis(5));
        }
        agent.gone.load(Ordering::SeqCst)
    };
    signal(agent.pid, false);
    if !gone(grace) {
        signal(agent.pid, true);
        gone(Duration::from_secs(2));
    }
    true
}

/// Stop the turn under way, if one is. The agent stays for the next message; one that has not
/// stopped in [`STOP_GRACE`] is killed, and its session reads `exited`, to be resumed. Writes to
/// the agent: never with the store held.
pub(crate) fn stop(engine: &Arc<Engine>, session_id: Id) {
    local::stop_loading(engine, session_id);
    checkout::stop_waiting(engine, session_id);
    let Some(agent) = agent(engine, session_id) else { return };
    let (stops, first) = {
        let mut turn = lock(&agent.turn);
        if !turn.working {
            return;
        }
        turn.stops += 1;
        (turn.stops, !std::mem::replace(&mut turn.stopping, true))
    };
    // The turn's end then reads as the person's own act, not as something that went wrong.
    if first {
        record(engine, session_id, &agent.name, &Event::Note { kind: "stopped".into(), text: "You stopped it.".into() });
    }
    let interrupt = json!({"type": "control_request", "request_id": format!("relay-stop-{stops}"), "request": {"subtype": "interrupt"}});
    let sent = write_line(&agent, &format!("{interrupt}\n")).is_ok();
    let weak = Arc::downgrade(engine);
    let watchdog = std::thread::Builder::new().name(format!("chat-{session_id}-stop")).spawn(move || {
        if sent {
            std::thread::sleep(STOP_GRACE);
        }
        // `stopping` goes at the turn's end: a turn the person started since is not this one.
        let stuck = {
            let turn = lock(&agent.turn);
            turn.working && turn.stopping && turn.stops == stops
        };
        let Some(engine) = weak.upgrade() else { return };
        // Still this start, still that turn: it never answered the stop. Its reader records
        // the exit.
        if stuck && lock(&engine.chats.live).get(&session_id).is_some_and(|a| a.serial == agent.serial) {
            signal(agent.pid, true);
        }
    });
    if watchdog.is_err() {
        tracing::warn!(session_id, "could not watch a stopped chat turn");
    }
}

/// The person's answer to what Claude asked before a call: stored now, and handed to the agent
/// by the returned step, to run once nothing is locked.
pub(crate) fn answer(engine: &Engine, session_id: Id, ask: &str, allow: bool, reason: Option<&str>) -> Result<impl FnOnce(Arc<Engine>) + Send + 'static, BusError> {
    let waiting = || BusError::not_found("chat.ask_unknown", format!("No ask {ask} waits in this chat"))
        .with_hint("it was answered, or its turn ended; an ask whose source is guardrail is answered with guardrail.confirm or guardrail.reject");
    let agent = agent(engine, session_id).ok_or_else(waiting)?;
    let input = lock(&agent.turn).asks.remove(ask).ok_or_else(waiting)?;
    let reason = reason.map(str::trim).filter(|r| !r.is_empty());
    let verdict = if allow {
        json!({"behavior": "allow", "updatedInput": input})
    } else {
        json!({"behavior": "deny", "message": reason.unwrap_or("The person said no.")})
    };
    let line = json!({"type": "control_response", "response": {"subtype": "success", "request_id": ask, "response": verdict}});
    answered(engine, session_id, &agent.name, ask, allow, reason);
    Ok(move |engine: Arc<Engine>| {
        emit_changed(&engine, session_id);
        if let Err(e) = write_line(&agent, &format!("{line}\n")) {
            record(&engine, session_id, &agent.name, &Event::Note { kind: "error".into(), text: format!("The agent did not take the answer: {e}") });
        }
    })
}

/// Close every chat's agent: the engine is stopping. Their sessions read `restorable`, as the
/// terminals' do, and each chat says `restart`.
pub(crate) fn shutdown(engine: &Engine) {
    let agents: Vec<Arc<Agent>> = lock(&engine.chats.live).drain().map(|(_, agent)| agent).collect();
    if agents.is_empty() {
        return;
    }
    let now = crate::time::now();
    {
        let conn = engine.store.lock();
        for agent in &agents {
            let _ = conn.execute(
                "UPDATE sessions SET state='restorable',pid=NULL,restore_reason='app_restart',updated_at=?1
                 WHERE id=?2 AND state IN ('spawning','running','idle','blocked')",
                params![now, agent.session_id],
            );
        }
    }
    for agent in &agents {
        *lock(&agent.closing) = Some(RESTART);
        signal(agent.pid, false);
    }
    // Said here, not left to each agent's reader: this process may be gone before they get to
    // it, and the file would then say it on the next start, at that start's time.
    for agent in &agents {
        unanswered(engine, agent);
        record(engine, agent.session_id, &agent.name, &Event::Ended { why: RESTART.into(), detail: None });
        let _ = with_db(engine, |db| db.set_live(agent.session_id, false));
    }
}

/// Mirror the guardrail's asks into the chats they were made from: an agent that asks Relay for
/// an exception (`guardrail.request`), or whose call a guardrail holds for the person's yes
/// (`guardrail.held`), shows a card in its chat, and the person's answer (`guardrail.confirm`,
/// `guardrail.reject`) closes it. An exception's ask is `guardrail-<id>`, a held call's
/// `hold-<id>`: only the first can be allowed for longer than once. One watcher per engine,
/// gone with it.
fn watch_guardrails(engine: &Arc<Engine>) {
    if engine.chats.watching.set(()).is_err() {
        return;
    }
    let weak: Weak<Engine> = Arc::downgrade(engine);
    let mut events = engine.subscribe();
    let _ = std::thread::Builder::new().name("chat-guardrails".into()).spawn(move || loop {
        let event = match events.blocking_recv() {
            Ok(event) => event,
            Err(tokio::sync::broadcast::error::RecvError::Lagged(_)) => continue,
            Err(tokio::sync::broadcast::error::RecvError::Closed) => return,
        };
        if event.ev == "mailbox.new" {
            if let Some(engine) = weak.upgrade() {
                mail_arrived(&engine, &event.payload);
            }
            continue;
        }
        let held = matches!(event.ev.as_str(), "guardrail.held" | "guardrail.resolved");
        let request = match event.ev.as_str() {
            "guardrail.requested" | crate::guardrail::grants::RESOLVED_EVENT => event.payload["request_id"].as_i64(),
            "guardrail.held" | "guardrail.resolved" => event.payload["hold_id"].as_i64(),
            _ => None,
        };
        let (Some(request), Some(engine)) = (request, weak.upgrade()) else { continue };
        let ask = format!("{}-{request}", if held { "hold" } else { "guardrail" });
        let p = &event.payload;
        if event.ev == "guardrail.held" {
            // An exception asked for is announced as a hold too; its card is the request's.
            if p["policy"] == crate::guardrail::grants::POLICY {
                continue;
            }
            let Some(agent) = p["session"].as_str().and_then(|name| lock(&engine.chats.live).values().find(|a| a.name == name).cloned()) else { continue };
            // What was held, as the hold keeps it: a command, or a write to a file. Tied to
            // the call that waits on it, so the chat reads as waiting for the person and the
            // card as the agent's own asks do.
            let gate = {
                let conn = engine.store.lock();
                crate::guardrail::frozen_envelope(&conn, request, false).map(|(frozen, _)| frozen.payload).unwrap_or_default()
            };
            let (call, tool, input) = match held_call(&engine, agent.session_id, &gate) {
                Some((call, tool, input)) => (Some(call), tool, input),
                None => match gate["command"].as_str() {
                    Some(command) => (None, "Bash".to_string(), json!({"command": command})),
                    None => (None, "Write".to_string(), json!({"file_path": gate["path"]})),
                },
            };
            if with_db(&engine, |db| db.ask(agent.session_id, &ask, "guardrail")).unwrap_or(false) {
                record(&engine, agent.session_id, &agent.name, &Event::Ask {
                    id: ask, source: "guardrail".into(), tool: Some(tool), call, title: String::new(), input,
                    reason: p["message"].as_str().map(str::to_string),
                });
                emit_changed(&engine, agent.session_id);
            }
        } else if event.ev == "guardrail.requested" {
            let Some(agent) = p["session"].as_str().and_then(|name| lock(&engine.chats.live).values().find(|a| a.name == name).cloned()) else { continue };
            if with_db(&engine, |db| db.ask(agent.session_id, &ask, "guardrail")).unwrap_or(false) {
                record(&engine, agent.session_id, &agent.name, &Event::Ask {
                    id: ask, source: "guardrail".into(), tool: None, call: None,
                    title: p["value"].as_str().unwrap_or_default().to_string(),
                    input: json!({"request_id": request, "kind": p["kind"], "value": p["value"], "scope": p["scope"]}),
                    reason: p["reason"].as_str().map(str::to_string),
                });
                emit_changed(&engine, agent.session_id);
            }
        } else if let Some(session_id) = with_db(&engine, |db| db.asked_in(&ask)).ok().flatten() {
            let name = session_of(&engine, session_id).map(|s| s.name).unwrap_or_default();
            if answered(&engine, session_id, &name, &ask, p["state"] == "confirmed", p["reason"].as_str()) {
                emit_changed(&engine, session_id);
            }
        }
    });
}

/// The call a hold keeps waiting, among the chat's newest events: its id, tool and input. The
/// newest call with no output yet that does what was held: a write to that file by a tool
/// that writes, or else a command, since a command's writes are held too.
fn held_call(engine: &Engine, session_id: Id, gate: &Value) -> Option<(String, String, Value)> {
    let page = with_db(engine, |db| db.page(session_id, None, None, 256 * 1024)).ok()?;
    let events: Vec<Value> = page.events().map(|e| e.event()).collect();
    let done: std::collections::HashSet<&str> = events.iter().filter(|e| e["t"] == "output").filter_map(|e| e["id"].as_str()).collect();
    let waiting = |fits: &dyn Fn(&str, &Value) -> bool| events.iter().rev().find_map(|e| {
        let (id, name) = (e["id"].as_str()?, e["name"].as_str()?);
        (e["t"] == "call" && !done.contains(id) && fits(name, &e["input"])).then(|| (id.to_string(), name.to_string(), e["input"].clone()))
    });
    let command = |name: &str, _: &Value| name == "Bash";
    match gate["path"].as_str() {
        Some(path) => waiting(&|name, input| {
            matches!(name, "Write" | "Edit" | "MultiEdit" | "NotebookEdit")
                && input["file_path"].as_str().or(input["notebook_path"].as_str()).is_some_and(|file| file.ends_with(path))
        }).or_else(|| waiting(&command)),
        None => waiting(&command),
    }
}

/// Read into the chat what its session's provider log holds and the chat does not: all of it
/// for a session that only ever ran in a terminal, and what a terminal added since for one that
/// was a chat in between. Nothing while an agent runs for it as a chat: the stream is the
/// source then, and the log repeats it.
pub fn sync(engine: &Engine, session: &Session) {
    if is_live(engine, session.id) {
        return;
    }
    let Some(reference) = session.provider_ref.as_deref() else { return };
    let Some(path) = crate::transcript::locate(Provider::Claude, reference, Path::new(&session.worktree)) else { return };
    let Ok(size) = std::fs::metadata(&path).map(|m| m.len()) else { return };
    let kept = with_db(engine, |db| db.kept(session.id)).ok().flatten().unwrap_or_default();
    let same = kept.log_ref.as_deref() == Some(reference);
    if same && kept.log_bytes == size {
        return;
    }
    // Records no newer than the chat's last event are in it already, from the stream or from
    // an earlier read: a log is never written by a terminal and a chat at once.
    let after = (kept.last_seq > 0).then(|| kept.updated_at.clone());
    let from = if same && kept.log_bytes < size { kept.log_bytes } else { 0 };
    let Ok((events, read_to)) = logged(&path, from, after.as_deref()) else { return };
    let read = (kept.log_ref.as_deref(), kept.log_bytes);
    if let Err(e) = with_db(engine, |db| db.import(session.id, &events, reference, read, read_to, &crate::time::now())) {
        tracing::warn!(session = %session.name, "reading a session's log into its chat failed: {}", e.message);
    }
}

/// The events of a provider log from byte `from` on, each with its record's time, leaving out
/// records not after `after`; and the byte after the last whole line read.
fn logged(path: &Path, from: u64, after: Option<&str>) -> std::io::Result<(Vec<(String, Event)>, u64)> {
    let mut file = std::fs::File::open(path)?;
    file.seek(SeekFrom::Start(from))?;
    let mut lines = BufReader::with_capacity(256 * 1024, file);
    let (mut reader, mut events, mut read_to, mut line) = (Reader::default(), Vec::new(), from, Vec::new());
    loop {
        line.clear();
        let n = lines.read_until(b'\n', &mut line)?;
        // A last line without its end is still being written: left for the next read.
        if n == 0 || line.last() != Some(&b'\n') {
            break;
        }
        read_to += n as u64;
        // Most of a log is what was sent to the model, megabytes a line: only the three kinds
        // of record a chat shows are parsed.
        let has = |needle: &[u8]| memchr::memmem::find(&line, needle).is_some();
        if !(has(b"\"type\":\"user\"") || has(b"\"type\":\"assistant\"") || has(b"compact_boundary")) {
            continue;
        }
        let Ok(record) = serde_json::from_slice::<Value>(&line) else { continue };
        let at = record["timestamp"].as_str().and_then(|t| t.parse::<jiff::Timestamp>().ok()).map(crate::time::stamp);
        if let (Some(at), Some(after)) = (&at, after) {
            if at.as_str() <= after {
                continue;
            }
        }
        let at = at.unwrap_or_else(crate::time::now);
        events.extend(reader.logged(&record).into_iter().map(|event| (at.clone(), event)));
    }
    Ok((events, read_to))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_notice_mailed_and_typed_is_one_notice() {
        // Each pair is what a site mails and what it types at the prompt.
        for (mailed, typed) in [
            ("Your render (turn 7) was ended: the person plays. Ask again later.", "Relay: your render was ended: the person plays. Ask again later."),
            ("The person is playing a game now. Please finish the bake in the next 5 minutes", "Relay: The person is playing a game now. Please finish the bake in the next 5 minutes"),
            ("The person approved your request 12.", "[Relay] The person approved your request 12."),
        ] {
            assert_eq!(notice_key(mailed), notice_key(typed), "{mailed}");
        }
        assert_ne!(notice_key("jade-urchin wrote: wire.rs is yours"), notice_key("spry-walrus wrote: wire.rs is yours"));
        assert_eq!(mail_line("system", "Your turn has come."), "Your turn has come.");
        assert_eq!(mail_line("user", "look at 12"), "The person sent you this: look at 12");
    }

    fn text(text: &str) -> Event {
        Event::Text { parent: None, text: text.into() }
    }

    #[test]
    fn events_are_numbered_and_a_finished_block_takes_its_partial_ones_place() {
        let db = Store::open_in_memory().unwrap();
        let at = "2026-12-15T00:00:00.000000000Z";
        assert_eq!(db.append(7, &Event::User { text: "Fix the build\nplease".into(), from: Who::Person, about: None, pictures: Vec::new() }, at).unwrap(), 1);
        let open = db.append(7, &Event::Open { parent: None, index: 0, block: relay_chat::Block::Text }, at).unwrap();
        db.append(7, &Event::Delta { parent: None, index: 0, piece: relay_chat::Piece::Text, text: "Do".into() }, at).unwrap();
        // A helper's partial events are its own.
        db.append(7, &Event::Delta { parent: Some("call".into()), index: 0, piece: relay_chat::Piece::Text, text: "x".into() }, at).unwrap();
        let done = db.append(7, &text("Done."), at).unwrap();
        assert_eq!(db.prune(7, None, open, done).unwrap(), 2);
        let page = db.page(7, None, None, GET_BUDGET).unwrap();
        assert_eq!(page.events().map(|e| (e.seq, e.event()["t"].as_str().unwrap().to_string())).collect::<Vec<_>>(), [(1, "user".to_string()), (4, "delta".into()), (5, "text".into())]);
        let kept = db.kept(7).unwrap().unwrap();
        assert_eq!((kept.title.as_str(), kept.preview.as_deref(), kept.last_seq), ("Fix the build", Some("Done."), 5));
        // A reader that keeps the last number gets what came after, and pages back before.
        assert_eq!(db.page(7, Some(4), None, GET_BUDGET).unwrap().events.len(), 1);
        let small = db.page(7, None, None, 1).unwrap();
        assert!(small.earlier && small.events.len() == 1 && small.events[0].0 == 5);
        assert_eq!(db.page(7, None, Some(5), GET_BUDGET).unwrap().events.len(), 2);
        // The text it is answered with is what the typed result would be.
        let chat: ChatView = serde_json::from_value(json!({"session": "a", "session_id": 7, "project_id": 1, "title": "\"é\"", "state": "idle", "model": null, "effort": null, "branch": "b", "worktree": "/w",
            "last_seq": 5, "preview": null, "asks": 0, "updated_at": at, "started_at": at})).unwrap();
        let typed = relay_bus::ops::chat::GetOut {
            chat: chat.clone(), earlier: page.earlier, later: page.later,
            events: page.events().map(|e| relay_bus::ops::chat::ChatEvent { seq: e.seq, at: e.at.to_string(), event: e.event() }).collect(),
        };
        assert_eq!(page.answer(&chat).unwrap(), serde_json::to_string(&typed).unwrap());
        // A piece's number follows on though the chat's own row is not written for it.
        assert_eq!(db.append(7, &Event::Delta { parent: None, index: 0, piece: relay_chat::Piece::Text, text: "a".into() }, at).unwrap(), 6);
        assert_eq!((db.kept(7).unwrap().unwrap().last_seq, db.append(7, &text("b"), at).unwrap(), db.kept(7).unwrap().unwrap().last_seq), (6, 7, 7));
    }

    #[test]
    fn a_chat_whose_agent_ran_when_the_engine_died_says_so_once() {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("chats.db");
        let now = crate::time::now();
        {
            let db = Store::open(&path).unwrap();
            db.append(3, &Event::User { text: "go".into(), from: Who::Person, about: None, pictures: Vec::new() }, &now).unwrap();
            db.append(3, &Event::Delta { parent: None, index: 0, piece: relay_chat::Piece::Text, text: "Half an ans".into() }, &now).unwrap();
            db.ask(3, "r1", "agent").unwrap();
            db.ask(3, "guardrail-9", "guardrail").unwrap();
            db.set_live(3, true).unwrap();
            // Killed here: nothing is closed.
        }
        for _ in 0..2 {
            let db = Store::open(&path).unwrap();
            let kinds: Vec<String> = db.page(3, None, None, GET_BUDGET).unwrap().events().map(|e| e.event()["t"].as_str().unwrap().to_string()).collect();
            assert_eq!(kinds, ["user", "delta", "answered", "ended"], "what was being written stays, and the restart is said once");
            // The guardrail's ask is the person's to answer still.
            assert_eq!(db.kept(3).unwrap().unwrap().asks, 1);
        }
    }

    #[test]
    fn a_log_is_read_from_where_the_chat_left_off() {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("log.jsonl");
        let record = |at: &str, kind: &str, content: Value| json!({"type": kind, "timestamp": at, "message": {"role": kind, "content": content}}).to_string();
        let first = [
            json!({"type": "api-request-blob", "message": {"content": "\"type\":\"user\" inside a blob is not a record"}}).to_string(),
            record("2026-12-01T10:00:00.100Z", "user", json!("Rename the flag")),
            record("2026-12-01T10:00:02.000Z", "assistant", json!([{"type": "text", "text": "Renamed."}])),
        ].join("\n") + "\n";
        std::fs::write(&path, &first).unwrap();
        let (events, read_to) = logged(&path, 0, None).unwrap();
        assert_eq!(events.iter().map(|(at, e)| (at.as_str(), e.clone())).collect::<Vec<_>>(), [
            ("2026-12-01T10:00:00.100000000Z", Event::User { text: "Rename the flag".into(), from: Who::Person, about: None, pictures: Vec::new() }),
            ("2026-12-01T10:00:02.000000000Z", text("Renamed.")),
        ]);
        assert_eq!(read_to, first.len() as u64);
        // A terminal adds a turn, and is still writing the next line.
        let more = record("2026-12-01T11:00:00.000Z", "user", json!("And the docs")) + "\n" + "{\"type\":\"assistant\",\"timest";
        std::fs::write(&path, format!("{first}{more}")).unwrap();
        let (events, next) = logged(&path, read_to, Some("2026-12-01T10:00:02.000000000Z")).unwrap();
        assert_eq!(events.len(), 1);
        assert_eq!(next as usize, first.len() + more.find('\n').unwrap() + 1, "the unfinished line is left for the next read");
        // The same log under another name (a resume that forked): only what is newer is read.
        let (again, _) = logged(&path, 0, Some("2026-12-01T10:00:02.000000000Z")).unwrap();
        assert_eq!(again, events);
    }

    #[test]
    fn a_log_read_into_a_chat_is_no_turn_under_way() {
        let db = Store::open_in_memory().unwrap();
        let (asked, said) = ("2026-12-01T10:00:00.100000000Z", "2026-12-01T10:00:02.000000000Z");
        let events = [(asked.to_string(), Event::User { text: "Rename the flag".into(), from: Who::Person, about: None, pictures: Vec::new() }), (said.to_string(), text("Renamed."))];
        assert!(db.import(4, &events, "ref", (None, 0), 100, said).unwrap());
        // A second reading of the same log, begun before the first was stored, stores nothing.
        assert!(!db.import(4, &events, "ref", (None, 0), 100, said).unwrap());
        let page = db.page(4, None, None, GET_BUDGET).unwrap();
        let stored: Vec<(i64, String, Event)> = page.events().map(|e| (e.seq, e.at.to_string(), serde_json::from_value(e.event()).unwrap())).collect();
        let screen = relay_chat::Screen::of(stored.iter().map(|(seq, at, event)| (*seq, at.as_str(), event)));
        assert!(!screen.working && screen.doing().is_none(), "a terminal's turns read as over, not as \"Working\" for good");
        assert_eq!(relay_chat::rows(&screen, "/w").len(), 2, "and the chat shows only what was said");
        // What it ends with stands in time with the log, so the next read starts after it.
        assert_eq!(db.kept(4).unwrap().unwrap().updated_at, said);
    }
}

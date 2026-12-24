//! Chats: an agent session run as a stream (docs/V5.md; the ops are `relay_bus::ops::chat`).
//!
//! A chat's agent is Claude Code started as `-p` with JSON lines both ways, in the session's
//! checkout and with the session's own launch: its hooks, its token, Relay's tools. The engine
//! holds its pipes where a terminal session has a PTY. Every line it writes is read into
//! [`relay_chat::Event`]s, and each event is stored in `chats.db` before anybody is told of it
//! (`chat.event`), so what a window showed is what the file holds, wherever the engine stops.
//!
//! `chats.db` sits beside the store behind its own mutex, as `threads.db` does: nothing here
//! takes the store's lock while holding it, and reading a chat never waits on a request. Since a
//! request holding the store may wait on it, it is held for short reads and writes alone: what
//! is long (a log read in, a chat counted, a closed chat forgotten) goes a slice at a time.
//!
//! An agent's turns are numbered ([`Turn`]): whatever is set going for one turn (the stop's
//! watchdog, a change of model) names it, and does nothing to another. What is written to an
//! agent goes through a writer of its own ([`Line`]), in order: one that stops reading holds up
//! nobody else's words.
//!
//! What ends, and how the chat says so:
//!
//! - a turn: Claude's `result` (`done`). Asks nobody answered are answered no.
//! - the agent: it left by itself (`ended` `exited`; the session reads `exited` too), Relay
//!   closed it for a park or a close (`closed`), or Relay stopped (`restart`). An engine that
//!   was killed says `restart` for it when it next opens the file ([`Store::settle`]). One that
//!   left for another model or effort (`chat.model`) says nothing: the next message resumes it.

use crate::engine::Engine;
use crate::handlers::design::ready::Ready;
use relay_bus::ops::chat::{About, ChatView};
use relay_bus::types::{Id, Provider, Session, SessionState};
use relay_bus::BusError;
use relay_chat::{Event, Parent, Reader, Who};
use rusqlite::{params, Connection, OptionalExtension};
use serde_json::{json, Value};
use std::collections::{HashMap, HashSet, VecDeque};
use std::io::{BufRead, BufReader, Read, Seek, SeekFrom, Write};
use std::path::Path;
use std::process::{ChildStdin, Command, Stdio};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{mpsc, Arc, Mutex, MutexGuard, OnceLock, Weak};
use std::time::{Duration, Instant};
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
/// What an agent is told of a call the person did not answer in time ([`set_aside`]).
const AWAY: &str = "Nobody answered yet, so this has not run. The question stays open in the chat and the answer comes to you as a \
    message. Go on with everything that does not need it, do not try it another way, and say in your report what still waits on it.";
/// The source of an ask its agent no longer waits on, which the person can still answer.
const ASIDE: &str = "aside";
/// Why a chat's agent ended when the engine stopped under it.
const RESTART: &str = "restart";
/// Why a chat's agent left for another model or effort (`chat.model`): said nowhere, since the
/// chat goes on with the next message.
const SWITCH: &str = "switch";
/// Why an agent whose start failed before its request committed was closed ([`abandon`]): said
/// nowhere, since the request said it failed.
const ABANDONED: &str = "abandoned";
/// The most events one hold of the chats' file reads or writes, where a chat is read or written
/// whole ([`tally`], [`sync`], [`forget`]): a request that holds the store may wait on the file.
const SLICE: usize = 1000;
/// What a reading or a forgetting of a chat waits between its slices, for a request waiting on
/// the file to take it: a mutex let go is taken again at once by the thread that let it go,
/// before the waiter it woke runs, and a slice after slice would hold the file all along.
const BETWEEN_SLICES: Duration = Duration::from_millis(1);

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
    log_bytes INTEGER NOT NULL DEFAULT 0,
    log_exact INTEGER NOT NULL DEFAULT 0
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

/// How long a project's commands took, their last lengths in seconds as a JSON list (`pace`).
const PACE: &str = "
CREATE TABLE pace (
    project_id INTEGER NOT NULL,
    command TEXT NOT NULL,
    lengths TEXT NOT NULL,
    at TEXT NOT NULL,
    PRIMARY KEY (project_id, command)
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
    /// The last turn was cut off mid-work (`ChatView::cut`).
    pub cut: bool,
    /// The provider log read into it, and how far.
    log_ref: Option<String>,
    log_bytes: u64,
    /// It holds the log up to `log_bytes` and nothing of it after: a read goes on from there and
    /// takes every record. Not so once an agent ran for it and did not say where its log ended
    /// ([`Store::set_live`]): a read then leaves out what is not newer than its last event.
    log_exact: bool,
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

/// The chat's last turn was cut off mid-work: after its newest message, its agent went (`exited`)
/// or Relay restarted (`restart`) before the turn was done, and no turn's end came after the
/// message. Read from the newest event back, so a chat that ran for long costs no more than its
/// last turn.
const KEPT_COLUMNS: &str = r#"c.session_id, c.title, c.updated_at, MAX(c.last_seq, COALESCE((SELECT MAX(e.seq) FROM event e WHERE e.session_id = c.session_id), 0)), c.preview, c.log_ref, c.log_bytes,
    (SELECT COUNT(*) FROM ask a WHERE a.session_id = c.session_id), c.log_exact,
    ((SELECT COUNT(*) FROM event z WHERE z.session_id = c.session_id AND z.partial = 0 AND z.body LIKE '{"t":"ended"%'
        AND (z.body LIKE '%"why":"restart"%' OR z.body LIKE '%"why":"exited"%')
        AND z.seq > (SELECT u.seq FROM event u WHERE u.session_id = c.session_id AND u.partial = 0 AND u.body LIKE '{"t":"user"%' ORDER BY u.seq DESC LIMIT 1)) > 0
     AND NOT EXISTS (SELECT 1 FROM event d WHERE d.session_id = c.session_id AND d.partial = 0 AND d.body LIKE '{"t":"done"%'
        AND d.seq > (SELECT u.seq FROM event u WHERE u.session_id = c.session_id AND u.partial = 0 AND u.body LIKE '{"t":"user"%' ORDER BY u.seq DESC LIMIT 1)))"#;

fn kept(row: &rusqlite::Row) -> rusqlite::Result<(Id, Kept)> {
    Ok((row.get(0)?, Kept {
        title: row.get(1)?, updated_at: row.get(2)?, last_seq: row.get(3)?, preview: row.get(4)?,
        log_ref: row.get(5)?, log_bytes: row.get::<_, i64>(6)?.max(0) as u64, asks: row.get(7)?, log_exact: row.get(8)?,
        cut: row.get::<_, i64>(9)? != 0,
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
        if version > 0 && version < 3 {
            // Whether a read of the log goes on with every record ([`Kept::log_exact`]): none of
            // an older file's does, as before.
            conn.execute_batch("ALTER TABLE chat ADD COLUMN log_exact INTEGER NOT NULL DEFAULT 0")?;
        }
        if version < 4 {
            conn.execute_batch(PACE)?;
            conn.pragma_update(None, "user_version", 4)?;
        }
        let store = Store { conn };
        store.settle(&crate::time::now())?;
        Ok(store)
    }

    /// What is known of how long the commands of `project` take. Those long unused go.
    pub(crate) fn pace(&self, project: Id) -> rusqlite::Result<HashMap<String, Vec<u32>>> {
        self.conn.execute("DELETE FROM pace WHERE at < ?1", [crate::time::days_ago(crate::pace::FORGOTTEN_DAYS)])?;
        let mut stmt = self.conn.prepare("SELECT command, lengths FROM pace WHERE project_id = ?1")?;
        let rows = stmt.query_map([project], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?)))?.collect::<Result<Vec<_>, _>>()?;
        Ok(rows.into_iter().map(|(command, lengths)| (command, serde_json::from_str(&lengths).unwrap_or_default())).collect())
    }

    pub(crate) fn set_pace(&self, project: Id, command: &str, lengths: &[u32]) -> rusqlite::Result<()> {
        self.conn.prepare_cached("INSERT INTO pace(project_id, command, lengths, at) VALUES (?1, ?2, ?3, ?4)
            ON CONFLICT(project_id, command) DO UPDATE SET lengths = excluded.lengths, at = excluded.at")?
            .execute(params![project, command, json!(lengths).to_string(), crate::time::now()])?;
        Ok(())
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

    /// Whether an agent runs for the chat, as [`Store::set_live`] said.
    fn live(&self, id: Id) -> rusqlite::Result<bool> {
        Ok(self.conn.prepare_cached("SELECT live FROM chat WHERE session_id = ?1")?.query_row([id], |r| r.get(0)).optional()?.unwrap_or(false))
    }

    pub fn kept(&self, id: Id) -> rusqlite::Result<Option<Kept>> {
        self.conn.prepare_cached(&format!("SELECT {KEPT_COLUMNS} FROM chat c WHERE c.session_id = ?1"))?.query_row([id], kept).optional().map(|k| k.map(|(_, k)| k))
    }

    /// The first `most` finished events of a chat after `after`, as stored, oldest first:
    /// `(seq, at, body)`.
    pub fn finished(&self, id: Id, after: i64, most: usize) -> rusqlite::Result<Vec<(i64, String, String)>> {
        self.conn.prepare_cached("SELECT seq, at, body FROM event WHERE session_id = ?1 AND seq > ?2 AND partial = 0 ORDER BY seq LIMIT ?3+0")?
            .query_map(params![id, after, most as i64], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?)))?.collect()
    }

    pub fn all(&self) -> rusqlite::Result<HashMap<Id, Kept>> {
        self.conn.prepare_cached(&format!("SELECT {KEPT_COLUMNS} FROM chat c"))?.query_map([], kept)?.collect()
    }

    /// Every chat the file holds.
    pub fn ids(&self) -> rusqlite::Result<Vec<Id>> {
        self.conn.prepare_cached("SELECT session_id FROM chat")?.query_map([], |r| r.get(0))?.collect()
    }

    /// The asks of `source` waiting in any chat: `(chat, ask)`.
    pub fn waiting(&self, source: &str) -> rusqlite::Result<Vec<(Id, String)>> {
        self.conn.prepare_cached("SELECT session_id, id FROM ask WHERE source = ?1")?.query_map([source], |r| Ok((r.get(0)?, r.get(1)?)))?.collect()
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

    /// Store `events` as the chat's next, in one write, each kept as its text in `bodies`
    /// ([`body_of`], made before the file is held): each one's number. `prune`: the last of
    /// them is a finished block, and takes the place of its parent's partial events from that
    /// number on.
    fn append_all(&self, id: Id, events: &[Event], bodies: &[String], at: &str, prune: Option<i64>) -> rusqlite::Result<Vec<i64>> {
        // A piece by itself is one row written, which needs no transaction around it.
        if let ([event], [body], None) = (events, bodies, prune) {
            if event.partial() {
                return Ok(vec![self.append_body(id, event, body, at)?]);
            }
        }
        let tx = self.conn.unchecked_transaction()?;
        let mut stored = Vec::with_capacity(events.len());
        for (event, body) in events.iter().zip(bodies) {
            stored.push(self.append_body(id, event, body, at)?);
        }
        if let (Some(from), Some(event), Some(seq)) = (prune, events.last(), stored.last()) {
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

    /// Events read from a provider's log, each with its own time and its text as kept
    /// ([`Logged`]), and the log and how far it was read with them (`to`); `read` is how far
    /// the chat had it read when they were read. Another reading that came first (the chat opened while a
    /// message is written to it) leaves this one out: stored twice, the history would be there
    /// twice for good; and while an agent runs for the chat, its stream is the source. False when
    /// it was left out. `last`: nothing more of this reading follows.
    /// A long log is stored a slice at a time ([`sync`]), each saying how far it read, so one
    /// cut short by the engine stopping is read on from there.
    pub fn import(&self, id: Id, events: &[Logged], to: (&str, u64), read: (Option<&str>, u64), last: bool, now: &str) -> rusqlite::Result<bool> {
        let tx = self.conn.unchecked_transaction()?;
        let kept = self.kept(id)?;
        if kept.as_ref().map_or((None, 0), |kept| (kept.log_ref.as_deref(), kept.log_bytes)) != read || self.live(id)? {
            return Ok(false);
        }
        self.ensure(id, now)?;
        for logged in events {
            self.append_body(id, &logged.event, &logged.body, &logged.at)?;
        }
        // A log holds no turn's end: what it read ran in a terminal, and no agent runs for the
        // chat now ([`sync`]). Read as a turn under way, the chat said "Working" for good.
        if let Some(logged) = events.last().filter(|logged| last && !logged.event.ends_turn()) {
            let closed = Event::Ended { why: "closed".into(), detail: None };
            self.append_body(id, &closed, &body_of(&closed)?, &logged.at)?;
        }
        self.set_log(id, to.0, to.1)?;
        tx.commit()?;
        Ok(true)
    }

    /// Name a chat: its first words no longer do.
    pub fn rename(&self, id: Id, title: &str, now: &str) -> rusqlite::Result<()> {
        self.ensure(id, now)?;
        self.conn.prepare_cached("UPDATE chat SET title = ?2 WHERE session_id = ?1")?.execute(params![id, title])?;
        Ok(())
    }

    /// The chat holds the log `log_ref` up to `log_bytes`, and nothing of it after
    /// ([`Kept::log_exact`]). Said of a chat no agent runs for alone: one that runs is the
    /// source, and an agent that left after another took its place no longer says how far.
    pub fn set_log(&self, id: Id, log_ref: &str, log_bytes: u64) -> rusqlite::Result<()> {
        self.conn.prepare_cached("UPDATE chat SET log_ref = ?2, log_bytes = ?3, log_exact = 1 WHERE session_id = ?1 AND live = 0")?.execute(params![id, log_ref, log_bytes as i64])?;
        Ok(())
    }

    /// Whether an agent runs for the chat. One that starts makes how far the log was read
    /// inexact until it says where the log ended as it left ([`ended`]): an engine that dies
    /// first leaves its words in the chat and in the log after that point.
    pub fn set_live(&self, id: Id, live: bool) -> rusqlite::Result<()> {
        let sql = if live { "UPDATE chat SET live = 1, log_exact = 0 WHERE session_id = ?1" } else { "UPDATE chat SET live = 0 WHERE session_id = ?1" };
        self.conn.prepare_cached(sql)?.execute([id])?;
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

    /// An ask its agent no longer waits on, still the person's to answer: whether it waited.
    fn set_aside(&self, id: Id, ask: &str) -> rusqlite::Result<bool> {
        Ok(self.conn.prepare_cached("UPDATE ask SET source = ?3 WHERE session_id = ?1 AND id = ?2")?.execute(params![id, ask, ASIDE])? > 0)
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
        // Redacted as every event is, and as the window is told it: a reason may hold a key.
        let body = body_of(&event)?;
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
    /// Forget a chat, `most` of its events at a time: true while it has more. Its asks and
    /// its row go with its last events.
    pub fn forget(&self, id: Id, most: usize) -> rusqlite::Result<bool> {
        let gone = self.conn
            .prepare_cached("DELETE FROM event WHERE session_id = ?1 AND seq IN (SELECT seq FROM event WHERE session_id = ?1 ORDER BY seq LIMIT ?2+0)")?
            .execute(params![id, most as i64])?;
        if gone >= most {
            return Ok(true);
        }
        self.conn.prepare_cached("DELETE FROM chat WHERE session_id = ?1")?.execute([id])?;
        Ok(false)
    }
}

/// An event read from a provider's log ([`logged`]): its record's time, the event and its text
/// as kept, and the byte of the log after its record.
#[derive(Debug, Clone, PartialEq)]
pub struct Logged {
    pub at: String,
    pub event: Event,
    pub body: String,
    pub end: u64,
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
    /// What is written to it, in order, by a thread of its own ([`writer`]), so an agent that
    /// stops reading holds up nobody: not the mail of the others, not a request. Gone when the
    /// agent is, which ends the thread.
    stdin: Mutex<Option<mpsc::Sender<Line>>>,
    /// Use [`turn_of`], which takes in what `chat_local` and `chat_checkout` set.
    turn: Mutex<Turn>,
    /// Why Relay closed it; unset while it runs, and when it leaves by itself.
    closing: Mutex<Option<&'static str>>,
    gone: AtomicBool,
    /// It runs on a model of this PC.
    local: Option<local::Local>,
    /// The effort it was started at; none is the person's own default.
    effort: Option<String>,
    /// Its temporary folder is over its limit and it was told so (`chat_tmp`).
    tmp_over: AtomicBool,
    /// What it was handed before it said anything: words it never read, should it leave first.
    /// Gone with its first line.
    unheard: Mutex<Option<Vec<String>>>,
    /// Claude has no conversation of the id it was to resume ([`conversation_gone`]).
    lost: AtomicBool,
}

impl Agent {
    /// Whether `piece` says nothing but its own words: the turn it is of is under way, or it is a
    /// helper's.
    fn goes_on(&self, piece: &Event) -> bool {
        piece.parent().is_some() || turn_of(self).working()
    }
}

/// Where an agent is in its turns.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
enum Phase {
    /// Waiting for words.
    #[default]
    Idle,
    /// A turn under way.
    Working,
    /// The person stopped the turn under way, which has not ended yet. Said once in the chat,
    /// however often they press.
    Stopping,
}

/// A call Claude asked about: its tool and its input.
#[derive(Debug, Clone)]
struct Asked {
    tool: String,
    input: Value,
}

impl Asked {
    /// Whether `other` is the same call: for a command what it runs and where, not how the agent
    /// describes it this time.
    fn same(&self, other: &Asked) -> bool {
        self.tool == other.tool && if self.tool == "Bash" {
            ["command", "dangerouslyDisableSandbox"].iter().all(|key| self.input[*key] == other.input[*key])
        } else {
            self.input == other.input
        }
    }
}

/// An agent's turn, and what it keeps while its turns go. Each turn it begins takes the next
/// number, and whatever is set going for a turn (the stop's watchdog, a change of model) names
/// the number it was for: it finds another one, or the same one in another phase, and does
/// nothing. A stop's watchdog once killed the person's next turn, and a stop's mark reached it.
#[derive(Default)]
struct Turn {
    /// The turn under way, or the last one; 0 before the first.
    number: u64,
    phase: Phase,
    /// The agent leaves once this turn is over: its model or effort changed during it
    /// ([`switched`]).
    leave_after: Option<u64>,
    /// `phase` is not idle. `chat_local` and `chat_checkout` set it themselves, to begin the
    /// turn that waited for a model or a checkout and to end it when nothing came of it;
    /// [`Turn::sync`] takes that in at the next [`turn_of`]. Nothing here sets it but
    /// [`Turn::set`].
    working: bool,
    /// Per agent (the chat's own, or a helper by its call), the first partial event no finished
    /// block has taken the place of.
    partial_from: HashMap<Parent, i64>,
    /// What Claude asked and waits on: its request's id and the input it asked about.
    asks: HashMap<String, Asked>,
    /// The person's rules changed since this agent was last told them: what they are now, to
    /// hand over with the person's next message. Empty text is "none is on".
    rules: Option<String>,
    /// What Relay last told this agent, and when: a notice that is both mailed and typed (a
    /// turn that ended, an answer) is said once.
    told: VecDeque<(Instant, String)>,
    /// The turn runs at a drawing's effort ([`pace`]); the chat's own is given back as it ends.
    quick: bool,
    /// Its conversation holds the design-canvas skill, handed with a message (`design::ready`).
    knows_design: bool,
}

impl Turn {
    fn working(&self) -> bool {
        self.phase != Phase::Idle
    }

    /// Still turn `number`, and in `phase`.
    fn is(&self, number: u64, phase: Phase) -> bool {
        self.number == number && self.phase == phase
    }

    fn set(&mut self, phase: Phase) {
        self.phase = phase;
        self.working = phase != Phase::Idle;
    }

    /// A turn begins, unless one is under way: its number.
    fn begin(&mut self) -> Option<u64> {
        if self.working() {
            return None;
        }
        self.number += 1;
        self.set(Phase::Working);
        Some(self.number)
    }

    /// The turn under way is over: its number, `None` when none was.
    fn end(&mut self) -> Option<u64> {
        if !self.working() {
            return None;
        }
        self.set(Phase::Idle);
        Some(self.number)
    }

    /// The person stops the turn under way: its number, and whether this is its first stop.
    /// `None` when none is under way.
    fn stop(&mut self) -> Option<(u64, bool)> {
        match self.phase {
            Phase::Idle => None,
            Phase::Working => {
                self.set(Phase::Stopping);
                Some((self.number, true))
            }
            Phase::Stopping => Some((self.number, false)),
        }
    }

    /// What `chat_local` or `chat_checkout` set of [`Turn::working`]: raised on an idle agent, a
    /// turn began; lowered on one at work, it ended.
    fn sync(&mut self) {
        match (self.working, self.phase) {
            (true, Phase::Idle) => {
                self.begin();
            }
            (false, Phase::Working | Phase::Stopping) => {
                self.end();
            }
            _ => {}
        }
    }
}

/// The agent's turn, with what was set from outside it taken in ([`Turn::sync`]).
fn turn_of(agent: &Agent) -> MutexGuard<'_, Turn> {
    let mut turn = lock(&agent.turn);
    turn.sync();
    turn
}

/// What runs once a line was written to its agent.
type Then = Box<dyn FnOnce(&Arc<Engine>) + Send>;

/// A line for an agent, queued for its writer ([`writer`]). `what` names it in the chat when the
/// agent did not take it ("message", "answer"); `then` runs once it was written.
struct Line {
    text: String,
    what: Option<&'static str>,
    then: Option<Then>,
}

/// Queue a line for the agent, after what was queued before it. Never waits on the agent: an
/// error only when its writer is gone, the agent with it.
fn send(agent: &Agent, text: String, what: Option<&'static str>, then: Option<Then>) -> std::io::Result<()> {
    let line = Line { text, what, then };
    match lock(&agent.stdin).as_ref() {
        Some(writer) if writer.send(line).is_ok() => Ok(()),
        _ => Err(std::io::Error::new(std::io::ErrorKind::BrokenPipe, "the agent has left")),
    }
}

/// Writes what is queued for one agent to its stdin, in order, until the agent is gone: a line
/// it did not take is said in its chat when it was one the person or Relay wrote. One thread per
/// agent, parked while nothing waits.
fn writer(engine: Weak<Engine>, session_id: Id, name: String, mut stdin: ChildStdin, lines: mpsc::Receiver<Line>) {
    for line in lines {
        let wrote = stdin.write_all(line.text.as_bytes()).and_then(|()| stdin.flush());
        let Some(engine) = engine.upgrade() else { return };
        match (wrote, line.what) {
            (Ok(()), _) => {
                if let Some(then) = line.then {
                    then(&engine);
                }
            }
            (Err(e), Some(what)) => {
                record(&engine, session_id, &name, &Event::Note { kind: "error".into(), text: format!("The agent did not take the {what}: {e}") });
            }
            (Err(_), None) => {}
        }
    }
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
    /// What the person wrote that no agent read, by chat: its checkout could not be made, or its
    /// agent left as it started. Handed with their next words ([`with_unread`]).
    unread: Mutex<HashMap<Id, Vec<String>>>,
    /// What each chat took, as far as it was last counted: the number of the last event in it.
    tallies: Mutex<HashMap<Id, (i64, relay_chat::Tally)>>,
    /// The chats of sessions closed while the engine runs ([`forget`]): nothing more is stored
    /// for them, whatever their agent's last words.
    forgotten: Mutex<HashSet<Id>>,
    /// The asks set aside while their agents went on ([`set_aside`]), by chat and ask.
    aside: Mutex<HashMap<(Id, String), Asked>>,
    /// What the person allowed after its ask was set aside: that call, once, is not asked again.
    passes: Mutex<HashMap<Id, Vec<Asked>>>,
    /// How long an ask holds its agent, in milliseconds, where a test says so; 0 is
    /// [`crate::hooks::HOLD_WAIT_S`].
    pub(crate) ask_wait_ms: AtomicU64,
    serial: AtomicU64,
    watching: OnceLock<()>,
    /// How long commands take, and the ones running (`pace`).
    pub(crate) pace: crate::pace::Pace,
}

fn lock<T>(m: &Mutex<T>) -> MutexGuard<'_, T> {
    m.lock().unwrap_or_else(|p| p.into_inner())
}

fn sql(e: rusqlite::Error) -> BusError {
    BusError::internal(format!("chats.db: {e}"))
}

/// What a chat took (`chat.tally`). Counted once and kept: asking again reads only the events
/// since, so a tab that asks every few seconds does not parse a long chat each time. The chats'
/// file is held for a [`SLICE`] of events at a time, never for the parsing: a long chat read
/// whole held it, and every request waiting on it, for as long as that took.
pub fn tally(engine: &Engine, id: Id) -> Result<relay_chat::Tally, BusError> {
    let (mut seq, mut tally) = lock(&engine.chats.tallies).get(&id).cloned().unwrap_or_default();
    let from = seq;
    loop {
        let news = with_db(engine, |db| db.finished(id, seq, SLICE))?;
        for (number, at, body) in &news {
            if let Ok(event) = serde_json::from_str(body) {
                tally.apply(at, &event);
            }
            seq = *number;
        }
        if news.len() < SLICE {
            break;
        }
    }
    if seq == from {
        return Ok(tally);
    }
    // Two askers at once count the same events: the one further along stays.
    let mut kept = lock(&engine.chats.tallies);
    if kept.get(&id).is_none_or(|(known, _)| *known < seq) {
        kept.insert(id, (seq, tally.clone()));
    }
    Ok(tally)
}

/// Runs `f` on `chats.db`, opening it beside the store on first use (in memory when the store
/// is, as in tests). Whoever opens it starts its watcher ([`watch`]): a card it holds can be
/// answered from then on, by whatever answers it.
pub fn with_db<T>(engine: &Engine, f: impl FnOnce(&Store) -> rusqlite::Result<T>) -> Result<T, BusError> {
    let mut slot = lock(&engine.chats.db);
    if slot.is_none() {
        let store = engine.store.path();
        let opened = if store == Path::new(":memory:") { Store::open_in_memory() } else { Store::open(&store.with_file_name("chats.db")) };
        *slot = Some(opened.map_err(sql)?);
        if let Some(engine) = engine.arc() {
            watch(&engine);
        }
    }
    f(slot.as_ref().expect("opened above")).map_err(sql)
}

/// The session was closed for good (a closed session never runs again): its chat is forgotten,
/// a [`SLICE`] of events at a time, as the store lets a closed session's screen go. What its
/// agent says after this is stored nowhere. Reads and writes the file for as long as the chat is
/// long: never with the store held.
pub(crate) fn forget(engine: &Engine, id: Id) {
    // What it came to stays, for the chats after it.
    crate::past::take_in(engine, id, true);
    lock(&engine.chats.forgotten).insert(id);
    lock(&engine.chats.aside).retain(|(chat, _), _| *chat != id);
    lock(&engine.chats.passes).remove(&id);
    lock(&engine.chats.tallies).remove(&id);
    lock(&engine.chats.unread).remove(&id);
    loop {
        match with_db(engine, |db| db.forget(id, SLICE)) {
            Ok(true) => std::thread::sleep(BETWEEN_SLICES),
            Ok(false) => break,
            Err(e) => {
                tracing::warn!(session_id = id, "forgetting a closed chat failed: {}", e.message);
                break;
            }
        }
    }
}

/// `words` of the person's went to no agent: kept for the next one that starts.
fn left_unread(engine: &Engine, session_id: Id, words: Vec<String>) {
    if !words.is_empty() {
        lock(&engine.chats.unread).entry(session_id).or_default().extend(words);
    }
}

/// The person's words with what they wrote before that no agent read, which the chat shows as
/// said: an agent told only "try again" would not know what.
fn with_unread(engine: &Engine, session_id: Id, text: &str) -> String {
    match lock(&engine.chats.unread).remove(&session_id) {
        Some(words) => format!("[Relay: no agent has read what the person wrote before this:]\n\n{}\n\n[Relay: now they write:]\n\n{text}", words.join("\n\n")),
        None => text.to_string(),
    }
}

/// Whether `said` is Claude's answer to a conversation it no longer has: it deletes its logs after
/// a while (30 days unless told otherwise), and a start that resumes one of them leaves at once,
/// every time.
pub(crate) fn conversation_gone(said: &str) -> bool {
    said.contains("No conversation found")
}

/// The most of an old conversation handed to an agent that starts it anew, in characters.
const RECAP: usize = 12_000;

/// How a conversation Claude no longer has went, for the agent that carries it on: `said` is who
/// spoke and what, newest first. `None` when nothing was said.
pub(crate) fn recap(said: impl Iterator<Item = (bool, String)>) -> Option<String> {
    let (mut turns, mut left) = (Vec::new(), RECAP);
    for (person, text) in said {
        let (text, _) = relay_chat::cut(text.trim(), left.min(3000));
        if text.is_empty() {
            continue;
        }
        left = left.saturating_sub(text.chars().count());
        turns.push(format!("{}: {text}", if person { "They" } else { "You" }));
        if left < 200 {
            break;
        }
    }
    turns.reverse();
    (!turns.is_empty()).then(|| format!("[Relay: Claude no longer keeps the log of this conversation, so you start it anew. It ended so:]\n\n{}", turns.join("\n\n")))
}

/// The chat's conversation is gone from Claude's side: the next start is a new one. The words the
/// agent was handed go to the agent that starts now, after how the chat ended.
fn start_anew(engine: &Arc<Engine>, agent: &Agent, words: Vec<String>) {
    let sid = agent.session_id;
    let forgotten = engine.system_write("chat.lost", Some(agent.req_id), Some(agent.project_id), Some(sid), json!({}), |tx, now| {
        tx.execute("UPDATE sessions SET provider_ref=NULL,updated_at=?1 WHERE id=?2", params![now, sid]).map_err(crate::engine::internal)?;
        Ok(((), Vec::new()))
    });
    if let Err(e) = forgotten {
        left_unread(engine, sid, words);
        tracing::warn!(session = %agent.name, "a conversation Claude no longer has could not be let go: {}", e.message);
        return;
    }
    record(engine, sid, &agent.name, &Event::Note { kind: "anew".into(), text: "Claude no longer has this conversation, so its agent starts anew with how it ended.".into() });
    let page = with_db(engine, |db| db.page(sid, None, None, GET_BUDGET)).ok();
    let events: Vec<Event> = page.iter().flat_map(Page::events).filter_map(|kept| serde_json::from_str(kept.body).ok()).collect();
    let said = events.into_iter().rev()
        // What waits to be read is handed on in full.
        .skip_while(|event| !matches!(event, Event::Text { .. } | Event::Done { .. }))
        .filter_map(|event| match event {
            Event::User { text, from: Who::Person, .. } => Some((true, text)),
            Event::Text { parent: None, text } => Some((false, text)),
            _ => None,
        });
    let mut told: Vec<String> = recap(said).into_iter().collect();
    if !told.is_empty() && !words.is_empty() {
        told.push("[Relay: now they write:]".into());
    }
    if words.is_empty() || agent.local.is_some() {
        // The person's next words start it.
        told.extend(words);
        left_unread(engine, sid, told);
        return;
    }
    told.extend(words);
    checkout::again(engine, sid, told);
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

/// The project the chat's agent works in, while one runs.
pub(crate) fn project_of(engine: &Engine, session_id: Id) -> Option<Id> {
    agent(engine, session_id).map(|agent| agent.project_id)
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

/// What a turn on the machine waits for, as the chat's status line reads it
/// (`relay_chat::status`); empty once it starts. Only a chat whose agent runs has one.
pub(crate) fn hold_note(engine: &Engine, session_id: Id, text: &str) {
    let Some(agent) = agent(engine, session_id) else { return };
    record(engine, session_id, &agent.name, &Event::Note { kind: relay_chat::HOLD.into(), text: text.to_string() });
    emit_changed(engine, session_id);
}

/// [`record`] for events that came together, in one write: their numbers, none when they could
/// not be stored. `prune` as in [`Store::append_all`].
fn record_all(engine: &Engine, session_id: Id, name: &str, events: &[Event], prune: Option<i64>) -> Vec<i64> {
    if events.is_empty() {
        return Vec::new();
    }
    let at = crate::time::now();
    let bodies = match events.iter().map(body_of).collect::<rusqlite::Result<Vec<_>>>() {
        Ok(bodies) => bodies,
        Err(e) => {
            tracing::warn!(session = name, "a chat event could not be written down: {e}");
            return Vec::new();
        }
    };
    // Told while the file is held, so events are told in the order of their numbers: a window
    // takes a number lower than the last it was told as one it already has. A forgotten chat is
    // looked for with the file held too: one forgotten between would be made again.
    let stored = with_db(engine, |db| {
        if lock(&engine.chats.forgotten).contains(&session_id) {
            return Ok(Vec::new());
        }
        let stored = db.append_all(session_id, events, &bodies, &at, prune)?;
        for (seq, body) in stored.iter().zip(&bodies) {
            told(engine, session_id, name, *seq, &at, body);
        }
        Ok(stored)
    });
    match stored {
        Ok(stored) => {
            crate::pace::heard(engine, session_id, events);
            stored
        }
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
    if let Some(chat) = as_now(engine, session_id) {
        engine.emit_system("chat.changed", json!({"chat": chat}));
    }
}

/// How the chat of `session_id` reads now; none for a session closed or gone: told of one, a
/// window would list it again.
pub(crate) fn as_now(engine: &Engine, session_id: Id) -> Option<ChatView> {
    let session = session_of(engine, session_id).filter(|session| session.state != SessionState::Closed)?;
    let kept = with_db(engine, |db| db.kept(session_id)).ok().flatten();
    Some(view(engine, &session, kept.as_ref()))
}

/// A session as a chat: what `chats.db` holds of it, and whether an agent runs.
pub fn view(engine: &Engine, session: &Session, kept: Option<&Kept>) -> ChatView {
    // Looked at before the agent: one just started for words that wait has none of them yet, and it
    // reads as working before they stop waiting (`local::deliver`). The other way round, the chat
    // read as done for the moment between.
    let loading = local::loading(engine, session.id) || checkout::waiting(engine, session.id);
    let state = match agent(engine, session.id) {
        _ if loading => "working",
        Some(agent) if turn_of(&agent).working() => "working",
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
        cut: state == "asleep" && kept.is_some_and(|k| k.cut),
        updated_at: kept.map(|k| k.updated_at.clone()).filter(|_| kept.is_some_and(|k| k.last_seq > 0)).unwrap_or_else(|| session.updated_at.clone()),
        started_at: session.created_at.clone(),
        pr: crate::chat_pr::of(engine, session.id),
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

/// Queue a message for the agent ([`send`]): a chat's words, written in order after what came
/// before them. An error only when its writer is gone; one the agent then does not take is said
/// in its chat by the writer.
fn write_line(agent: &Agent, line: &str) -> std::io::Result<()> {
    send(agent, line.to_string(), Some("message"), None)
}

/// Write `text` into the session's running chat: stored now, and handed to the agent by the
/// returned step, to run once nothing is locked. `None` when no agent runs for it.
pub(crate) fn say(engine: &Engine, session_id: Id, text: &str, from: Who) -> Option<(i64, impl FnOnce(Arc<Engine>) + Send + 'static)> {
    say_with(engine, session_id, text, from, None, None, Vec::new(), &Ready::default())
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
    // The folder is in the agent's own, which it writes: held open without following a link, and
    // each copy made new in it, so a `pictures` or a picture's name it made a link to elsewhere
    // is refused rather than written through.
    let folder = open_folder(&dir).map_err(|error| failed(&dir, error))?;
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
        let named = format!("{stamp}-{n}.{kind}");
        let to = dir.join(&named);
        copy_new(from, &folder, &named).map_err(|error| failed(from, error))?;
        kept.push(to.to_string_lossy().into_owned());
    }
    Ok(kept)
}

/// The most pictures of one call's answer kept for the person, and the largest of them.
const MAX_ANSWER_PICTURES: usize = 8;
const MAX_ANSWER_PICTURE: usize = 8 << 20;

/// The pictures the answer to call `call` in a stream `line` carries (a design's render, a
/// picture sheet, a picture file read), written to the chat's own folder for the person to see
/// under the call: their paths. The stream is where they exist; the chat's record keeps the
/// paths, never the bytes. Nothing kept for one that is not a picture Claude reads, too large,
/// or past [`MAX_ANSWER_PICTURES`]. On the reader's thread, never with the store held.
fn answer_pictures(engine: &Engine, session: &str, line: &Value, call: &str) -> Vec<String> {
    use base64::Engine as _;
    use std::os::unix::fs::DirBuilderExt;
    let Some(block) = line["message"]["content"].as_array().and_then(|blocks| blocks.iter().find(|b| b["type"] == "tool_result" && b["tool_use_id"] == call)) else {
        return Vec::new();
    };
    let Some(parts) = block["content"].as_array() else { return Vec::new() };
    let images: Vec<&str> = parts.iter().filter(|part| part["type"] == "image")
        // Claude's own shape, `source.data`, and MCP's, `data`.
        .filter_map(|part| part["source"]["data"].as_str().or(part["data"].as_str()))
        .take(MAX_ANSWER_PICTURES).collect();
    if images.is_empty() {
        return Vec::new();
    }
    let dir = engine.chat_tmp().join(session).join("pictures");
    if std::fs::DirBuilder::new().recursive(true).mode(0o700).create(&dir).is_err() {
        return Vec::new();
    }
    let Ok(folder) = open_folder(&dir) else { return Vec::new() };
    // A call's id is the model's (`toolu_…`): only its plain characters name a file.
    let call: String = call.chars().filter(|c| c.is_ascii_alphanumeric() || *c == '_' || *c == '-').take(64).collect();
    let mut kept = Vec::new();
    for (n, data) in images.into_iter().enumerate() {
        if data.len() > MAX_ANSWER_PICTURE / 3 * 4 + 4 {
            continue;
        }
        let Ok(bytes) = base64::engine::general_purpose::STANDARD.decode(data) else { continue };
        let Some(kind) = picture_kind(&bytes[..bytes.len().min(12)]) else { continue };
        let named = format!("answer-{call}-{n}.{kind}");
        match write_new(&folder, &named, &bytes) {
            Ok(()) => kept.push(dir.join(&named).to_string_lossy().into_owned()),
            // The same answer read again (a log read in after a restart): the file it left.
            Err(error) if error.kind() == std::io::ErrorKind::AlreadyExists => kept.push(dir.join(&named).to_string_lossy().into_owned()),
            Err(error) => tracing::debug!(%error, "a picture of a call's answer was not kept"),
        }
    }
    kept
}

/// `bytes` written to a file `name` made new in `folder`, as [`copy_new`] does.
fn write_new(folder: &std::os::fd::OwnedFd, name: &str, bytes: &[u8]) -> std::io::Result<()> {
    use std::io::Write as _;
    use std::os::fd::{AsRawFd, FromRawFd, OwnedFd};
    let name = std::ffi::CString::new(name).map_err(std::io::Error::other)?;
    // SAFETY: `folder` is held open and `name` ends in a NUL.
    let fd = unsafe { libc::openat(folder.as_raw_fd(), name.as_ptr(), libc::O_WRONLY | libc::O_CREAT | libc::O_EXCL | libc::O_NOFOLLOW | libc::O_CLOEXEC, 0o600 as libc::c_uint) };
    if fd < 0 {
        return Err(std::io::Error::last_os_error());
    }
    // SAFETY: a descriptor just opened, which nothing else holds.
    std::fs::File::from(unsafe { OwnedFd::from_raw_fd(fd) }).write_all(bytes)
}

/// `dir`, a folder, held open; refused when it is a link.
fn open_folder(dir: &Path) -> std::io::Result<std::os::fd::OwnedFd> {
    use std::os::unix::fs::OpenOptionsExt;
    let folder = std::fs::OpenOptions::new().read(true).custom_flags(libc::O_DIRECTORY | libc::O_NOFOLLOW).open(dir)?;
    Ok(folder.into())
}

/// `from` copied to a file `name` made new in `folder`: one already there, a link included, is
/// refused (`O_EXCL`), never written through.
fn copy_new(from: &Path, folder: &std::os::fd::OwnedFd, name: &str) -> std::io::Result<()> {
    use std::os::fd::{AsRawFd, FromRawFd, OwnedFd};
    let name = std::ffi::CString::new(name).map_err(std::io::Error::other)?;
    // SAFETY: `folder` is held open and `name` ends in a NUL.
    let fd = unsafe { libc::openat(folder.as_raw_fd(), name.as_ptr(), libc::O_WRONLY | libc::O_CREAT | libc::O_EXCL | libc::O_NOFOLLOW | libc::O_CLOEXEC, 0o600 as libc::c_uint) };
    if fd < 0 {
        return Err(std::io::Error::last_os_error());
    }
    // SAFETY: a descriptor just opened, which nothing else holds.
    let mut to = std::fs::File::from(unsafe { OwnedFd::from_raw_fd(fd) });
    std::io::copy(&mut std::fs::File::open(from)?, &mut to)?;
    Ok(())
}

/// [`say`], with words of Relay's own after the person's (`also`: mail that waited for the
/// agent to start; `about`: what the words are about, a layer picked on a design). The chat
/// keeps what the person wrote, with `about`'s few words over it and the `pictures` sent with
/// it ([`keep_pictures`]); the agent reads all of it. `ready` is what a message that asks for a
/// drawing goes with, and whether its turn is run quick ([`Turn::quick`]).
#[allow(clippy::too_many_arguments)]
pub(crate) fn say_with(engine: &Engine, session_id: Id, text: &str, from: Who, also: Option<String>, about: Option<&About>, pictures: Vec<String>, ready: &Ready) -> Option<(i64, impl FnOnce(Arc<Engine>) + Send + 'static)> {
    let agent = agent(engine, session_id)?;
    let mut told = as_told(text, about, &pictures);
    if from == Who::Person {
        told = with_unread(engine, session_id, &told);
    }
    let seq = record(engine, session_id, &agent.name, &Event::User { text: text.to_string(), from, about: about.map(|about| about.label.trim().to_string()), pictures })?;
    let text = told.as_str();
    let (started, rules, pace) = {
        let mut turn = turn_of(&agent);
        // Rules that changed ride on the person's own words, not on Relay's.
        let rules = if from == Who::Person { turn.rules.take() } else { None };
        let started = turn.begin().is_some();
        // Words that join a turn under way slow it to its own pace when they ask for no drawing,
        // and never quicken it: it may be on something else.
        let pace = if started || (from == Who::Person && !ready.quick) { pace(&agent, &mut turn, ready.quick) } else { None };
        turn.knows_design |= ready.skill;
        (started, rules, pace)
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
    if let Some(undone) = crate::undo::news(engine, session_id) {
        whole.push_str(&format!("\n\n[Relay: {undone}]"));
    }
    if let Some(told) = &ready.told {
        whole.push_str(&format!("\n\n[Relay: {told}]"));
    }
    if from == Who::Person {
        hand(&agent, &whole);
    }
    let line = pace.unwrap_or_default() + &user_line(&whole);
    Some((seq, move |engine: Arc<Engine>| {
        if started {
            emit_changed(&engine, session_id);
        }
        // Queued, never waited on: the agent's own writer writes it after what came before.
        let then = heard.map(|answers| Box::new(move |engine: &Arc<Engine>| {
            crate::threads::proposals::told(engine, &answers);
            crate::local_models::touch(engine);
        }) as Then);
        // Its reader says the rest when the pipe closes; this says the words went nowhere.
        if let Err(e) = send(&agent, line, Some("message"), then) {
            record(&engine, session_id, &agent.name, &Event::Note { kind: "error".into(), text: format!("The agent did not take the message: {e}") });
        }
    }))
}

/// `words` are on their way to an agent that has said nothing yet: kept until it does.
fn hand(agent: &Agent, words: &str) {
    if let Some(unheard) = lock(&agent.unheard).as_mut() {
        unheard.push(words.to_string());
    }
}

/// Hand an agent that has just started what waited for it; `quick` when it asks for a drawing.
fn give(agent: &Agent, words: &str, quick: bool) -> std::io::Result<()> {
    hand(agent, words);
    let pace = pace(agent, &mut turn_of(agent), quick);
    write_line(agent, &(pace.unwrap_or_default() + &user_line(words)))
}

/// What Relay's own effort requests are numbered with: their answers say nothing of the chat.
const PACE_ID: &str = "relay-pace-";

/// The line that runs the turn about to start at a drawing's effort (`quick`), or gives the chat
/// back its own after one: Claude Code takes it on the agent as it runs, in milliseconds, with no
/// new start. `None` when nothing changes. A Claude Code that does not know the request answers
/// with an error, and the turn runs as it would have.
fn pace(agent: &Agent, turn: &mut Turn, quick: bool) -> Option<String> {
    let quick = quick && agent.local.is_none() && agent.effort.as_deref() != Some(crate::handlers::design::ready::QUICK);
    if std::mem::replace(&mut turn.quick, quick) == quick {
        return None;
    }
    // Null is the person's own default, which a chat with no effort of its own runs at.
    let effort = if quick { Some(crate::handlers::design::ready::QUICK) } else { agent.effort.as_deref() };
    let ask = json!({"type": "control_request", "request_id": format!("{PACE_ID}{}", Uuid::new_v4().simple()),
        "request": {"subtype": "apply_flag_settings", "settings": {"effortLevel": effort}}});
    Some(format!("{ask}\n"))
}

/// Whether the chat's agent was handed the design-canvas skill, or will be with the words that wait
/// for its checkout, and its conversation still holds it.
pub(crate) fn knows_design(engine: &Engine, session_id: Id) -> bool {
    match agent(engine, session_id) {
        Some(agent) => turn_of(&agent).knows_design,
        None => checkout::knows_design(engine, session_id),
    }
}

/// Whether the chat's last turn drew: what a short change with nothing picked is then about.
pub(crate) fn drew_last(engine: &Engine, session_id: Id) -> bool {
    let Ok(page) = with_db(engine, |db| db.page(session_id, None, None, 64 * 1024)) else { return false };
    let mut drew = false;
    for event in page.events().map(|event| event.event()) {
        match event["t"].as_str() {
            Some("user") => drew = false,
            Some("call") => drew |= event["name"].as_str().is_some_and(|name| name.ends_with("design.draw") || name.ends_with("design_draw")),
            _ => {}
        }
    }
    drew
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
        turn_of(agent).rules = Some(rules.clone());
    }
}

/// Start a turn in an idle chat with Relay's own words (mail, a wake), as [`Engine::wake`] types
/// them into a terminal. False when no agent runs for the session or it is mid-turn.
pub(crate) fn wake(engine: &Engine, session_id: Id, text: &str) -> bool {
    tell(engine, session_id, text, false, true)
}

/// How long two of Relay's notices that start alike count as one.
const SAID_ONCE: std::time::Duration = std::time::Duration::from_secs(10);

/// What makes two notices the same one: their words, without Relay's own prefix and a turn's
/// number, which the mailed form of a notice has and the typed one does not. All of them: two
/// answers to asks whose titles start alike are two notices.
fn notice_key(text: &str) -> String {
    let text = text.trim_start();
    let text = text.strip_prefix("Relay: ").or_else(|| text.strip_prefix("[Relay] ")).unwrap_or(text);
    let number = |from: usize| {
        let to = from + text[from..].find(')')? + 1;
        let inner = &text[from + " (turn ".len()..to - 1];
        (!inner.is_empty() && inner.bytes().all(|b| b.is_ascii_digit())).then_some((from, to))
    };
    let text = match text.find(" (turn ").and_then(number) {
        Some((from, to)) => format!("{}{}", &text[..from], &text[to..]),
        None => text.to_string(),
    };
    text.chars().flat_map(char::to_lowercase).collect()
}

/// Relay's own words to a chat's agent. Idle, they start a turn. At work, they join the turn
/// when `at_work` (mail: the agent reads it at its next step, as it reads what the person adds),
/// and are refused otherwise. A notice of Relay's (`once`) it was told moments ago is not said
/// twice; what the person or a peer sends always is, however alike it starts. True when the
/// agent has it.
pub(crate) fn tell(engine: &Engine, session_id: Id, text: &str, at_work: bool, once: bool) -> bool {
    let Some(agent) = agent(engine, session_id) else { return false };
    {
        let mut turn = turn_of(&agent);
        let (now, key) = (Instant::now(), notice_key(text));
        turn.told.retain(|(at, _)| now.duration_since(*at) < SAID_ONCE);
        if once && turn.told.iter().any(|(_, told)| *told == key) {
            return true;
        }
        if turn.working() && !at_work {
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

/// Relay's own words to a chat, whether its agent runs or not: one asleep is started to read them,
/// as the person's next words would start it. False when it can take none now (it runs in a
/// terminal, its checkout is being made).
pub(crate) fn rouse(engine: &Arc<Engine>, session: &Session, text: &str) -> bool {
    if tell(engine, session.id, text, true, false) {
        return true;
    }
    if engine.pty(session.id).is_some_and(|pty| !pty.exited()) || checkout::making(engine, session.id) || !Path::new(&session.worktree).exists() {
        return false;
    }
    if record(engine, session.id, &session.name, &Event::User { text: text.to_string(), from: Who::Relay, about: None, pictures: Vec::new() }).is_none() {
        return false;
    }
    checkout::again(engine, session.id, vec![text.to_string()]);
    true
}

/// The last thing a chat's agent wrote: what its turn came to.
pub(crate) fn last_words(engine: &Engine, session_id: Id) -> Option<String> {
    let page = with_db(engine, |db| db.page(session_id, None, None, 64 * 1024)).ok()?;
    let mut last = None;
    for event in page.events() {
        if let Ok(Event::Text { parent: None, text, .. }) = serde_json::from_value(event.event()) {
            last = Some(text);
        }
    }
    last
}

/// Whether the chat's temporary folder is over its limit and its agent was told: sets it, and
/// answers what it was.
pub(crate) fn over_tmp(engine: &Engine, session_id: Id, over: bool) -> bool {
    agent(engine, session_id).is_some_and(|agent| agent.tmp_over.swap(over, Ordering::SeqCst))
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
        hand_mail(engine, &agent, id, project, from, text);
    }
}

/// Hand one message to a chat's agent. Queued for its writer: the agent's slowness is its own.
fn hand_mail(engine: &Arc<Engine>, agent: &Agent, id: Id, project: Id, from: &str, text: &str) {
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
        Ok(false) => return,
        Err(error) => {
            tracing::warn!(message = id, %error, "mail for a chat could not be marked read");
            return;
        }
    }
    // Its agent left meanwhile: the mail waits for the next words written to it.
    if !tell(engine, agent.session_id, &mail_line(from, text), true, from == "system") {
        if let Err(error) = mark(false) {
            tracing::warn!(message = id, %error, "mail a chat was not handed stays read");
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
/// [`WAITING_MAIL_DAYS`] days. Not handed: what the session sent itself, news about the session
/// itself ("calm-otter finished: …" is what it said), and news of other sessions from before it last wrote, which
/// it was told while it ran. Older mail is counted, with the op that lists it.
pub(crate) fn waiting_mail(tx: &rusqlite::Transaction, session_id: Id, now: &str) -> Result<(Option<String>, Vec<Id>), BusError> {
    struct Waiting { id: Id, from: String, text: String, old_news: bool, stale: bool }
    let waiting: Vec<Waiting> = {
        let mut read = tx.prepare_cached(
            "SELECT m.id, m.from_session, m.text,
                    m.from_session = s.name OR m.from_session = 'system' AND m.to_spec = '*' AND (substr(m.text, 1, length(s.name) + 1) = s.name || ' '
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
        lines.push(format!("- {unsaid} older {} marked read unshown: `relay q mailbox.list '{{\"project_id\":{project},\"session\":\"{name}\"}}'` lists them",
            if unsaid == 1 { "message was" } else { "messages were" }));
    }
    let heading = match handed.len() {
        0 => "mail came while you were away".to_string(),
        1 => "one message came while you were away".to_string(),
        n => format!("{n} messages came while you were away"),
    };
    Ok((Some(format!("{heading}:\n{}", lines.join("\n"))), ids))
}

/// Claude Code's limits on one shell command, raised for a chat: by its own default a command
/// stops at 2 minutes and may ask for 10 at most, shorter than a cold game build, and a build
/// killed there is often started again beside the link still writing. Ten minutes by default,
/// an hour when asked; longer goes through `relay turn --background` (told.rs).
const SHELL_LIMITS: [(&str, &str); 2] = [("BASH_DEFAULT_TIMEOUT_MS", "600000"), ("BASH_MAX_TIMEOUT_MS", "3600000")];

/// [`SHELL_LIMITS`] that the person (`set`) has not set themselves.
fn shell_limits(set: impl Fn(&str) -> bool) -> Vec<(&'static str, &'static str)> {
    SHELL_LIMITS.into_iter().filter(|(name, _)| !set(name)).collect()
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
    for (name, value) in shell_limits(|name| std::env::var_os(name).is_some() || spec.env.iter().any(|(set, _)| set == name)) {
        cmd.env(name, value);
    }
    // Its own session and group: a close reaches its tools and its MCP servers too, and what they
    // leave behind is known as theirs.
    let mut child = crate::orphans::agent(&mut cmd).map_err(|e| failed(&format!("spawning {}: {e}", spec.cmd)))?;
    let (Some(stdin), Some(stdout), Some(mut stderr)) = (child.stdin.take(), child.stdout.take(), child.stderr.take()) else {
        let _ = child.kill();
        return Err(failed("could not open the agent's pipes"));
    };
    let pid = child.id();
    // Its writer first: nothing is written to it any other way.
    let (lines, queued) = mpsc::channel();
    let (weak, sid, name) = (Arc::downgrade(engine), session.id, session.name.clone());
    if let Err(e) = std::thread::Builder::new().name(format!("chat-{}-stdin", session.id)).spawn(move || writer(weak, sid, name, stdin, queued)) {
        let _ = child.kill();
        let _ = child.wait();
        return Err(failed(&format!("could not write to the agent: {e}")));
    }
    let started = Arc::new(Agent {
        session_id: session.id, name: session.name.clone(), project_id: session.project_id, worktree: session.worktree.clone(), pid,
        serial: engine.chats.serial.fetch_add(1, Ordering::Relaxed) + 1, epoch: spec.epoch, req_id,
        stdin: Mutex::new(Some(lines)), turn: Mutex::default(), closing: Mutex::new(None), gone: AtomicBool::new(false),
        local: local::starting(engine, session.id), tmp_over: AtomicBool::new(false),
        unheard: Mutex::new(Some(Vec::new())), lost: AtomicBool::new(false), effort: session.effort.clone(),
    });
    // Known to the socket door before it can ask for anything: its MCP server connects at once.
    // The one it takes the place of is shut with the agents let go: its reader holds its own
    // `closing` and then looks for the agents ([`stored`]).
    let replaced = lock(&engine.chats.live).insert(session.id, started.clone());
    if let Some(replaced) = replaced {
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
            // Why it left may still be on its way to be read.
            if code != Some(0) && lock(&tail).is_empty() {
                std::thread::sleep(Duration::from_millis(50));
            }
            if let Some(engine) = weak.upgrade() {
                ended(&engine, &agent, code, &lock(&tail));
            }
        }))
    });
    if let Err(error) = watched {
        lock(&engine.chats.live).remove(&session.id);
        lock(&started.stdin).take();
        shut(&started, "closed");
        return Err(error);
    }
    Ok(pid)
}

/// The agent of `session_id` that request `req_id` started, and that request then failed
/// (`chat.write`, `chat.start`): its session's row, rolled back, says nothing of it, so it goes,
/// and its chat says nothing. A failed write left it running for good, with no row that knew it.
pub(crate) fn abandon(engine: &Engine, session_id: Id, req_id: Uuid) {
    let agent = {
        let mut live = lock(&engine.chats.live);
        if !live.get(&session_id).is_some_and(|agent| agent.req_id == req_id) {
            return;
        }
        live.remove(&session_id)
    };
    let Some(agent) = agent else { return };
    let _ = with_db(engine, |db| db.set_live(session_id, false));
    shut(&agent, ABANDONED);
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
            prune = turn_of(agent).partial_from.remove(&last.parent().map(str::to_string));
        }
        events.push(last);
    }
    // Held while it is stored, so the stop's own line ([`shutdown`]) is the chat's last:
    // nothing else is locked under it.
    let numbers = {
        let closing = lock(&agent.closing);
        if *closing == Some(RESTART) || superseded(engine, agent) {
            return false;
        }
        record_all(engine, agent.session_id, &agent.name, &events, prune)
    };
    let mut turn = turn_of(agent);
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

/// Whether another agent of the same chat runs in this one's place: what this one still says
/// is no longer the chat's (an agent closed for a park writes on for a moment, and the person
/// may write again within it).
fn superseded(engine: &Engine, agent: &Agent) -> bool {
    lock(&engine.chats.live).get(&agent.session_id).is_some_and(|live| live.serial != agent.serial)
}

/// Whether this agent is the one its chat runs now.
fn current(engine: &Engine, agent: &Agent) -> bool {
    lock(&engine.chats.live).get(&agent.session_id).is_some_and(|live| live.serial == agent.serial)
}

/// One line the agent wrote. The pieces of a reply gather in `pieces`, stored before anything
/// else is, or when nothing more waits to be read ([`stored`]).
fn heard(engine: &Arc<Engine>, agent: &Arc<Agent>, reader: &mut Reader, pieces: &mut Vec<Event>, line: &Value) {
    if line["type"] == "control_response" && line["response"]["request_id"].as_str().is_some_and(|id| id.starts_with(PACE_ID)) {
        return;
    }
    if line["type"] == "control_request" {
        let Some(id) = line["request_id"].as_str() else { return };
        if line["request"]["subtype"] == "can_use_tool" {
            let asked = Asked { tool: line["request"]["tool_name"].as_str().unwrap_or_default().to_string(), input: line["request"]["input"].clone() };
            if passes(engine, agent.session_id, &asked) {
                let allow = json!({"type": "control_response", "response": {"subtype": "success", "request_id": id, "response": {"behavior": "allow", "updatedInput": asked.input}}});
                let _ = send(agent, format!("{allow}\n"), None, None);
                return;
            }
            turn_of(agent).asks.insert(id.to_string(), asked);
            wait_on(engine, agent, id);
        } else {
            // Something only a program built on Claude's own kit answers: said so, so it does
            // not wait for an answer that will never come.
            let refusal = json!({"type": "control_response", "response": {"subtype": "error", "request_id": id, "error": "Relay does not answer this request"}});
            let _ = send(agent, format!("{refusal}\n"), None, None);
            return;
        }
    }
    // Its start failed on a conversation that is gone: not a turn's end, and nothing was read.
    if line["type"] == "result" && line["is_error"] == true && lock(&agent.unheard).is_some() && conversation_gone(&line.to_string()) {
        agent.lost.store(true, Ordering::SeqCst);
        return;
    }
    lock(&agent.unheard).take();
    if line["type"] == "rate_limit_event" {
        crate::usage::heard_claude(&line["rate_limit_info"]);
    }
    if let Some(local) = &agent.local {
        local.observe(line);
    }
    for mut event in reader.read(line) {
        // What it writes after the engine said it stopped was shown to nobody, and what it
        // writes once another agent took its place is not the chat's.
        if *lock(&agent.closing) == Some(RESTART) || superseded(engine, agent) {
            return;
        }
        // A local model's answer is checked before its turn is over; figures that do not match
        // go back to it, and the turn goes on.
        if let (Some(local), Event::Done { ok: true, tokens_out, .. }) = (&agent.local, &event) {
            if local.finished(engine, agent, *tokens_out) {
                continue;
            }
        }
        // What a call answered in pictures is kept as files the person's window shows.
        if let Event::Output { id, pictures, .. } = &mut event {
            *pictures = answer_pictures(engine, &agent.name, line, id);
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
            // Summed up, its conversation no longer holds the skill.
            Event::Note { kind, .. } if kind == "compacted" => turn_of(agent).knows_design = false,
            Event::Done { .. } => {
                unanswered(engine, agent, current(engine, agent));
                crate::chat_tmp::after_turn(engine, agent.session_id, &agent.name);
                // An interrupted turn runs no Stop hook.
                crate::undo::turn_ends(engine, agent.session_id);
                // A turn pushes, opens and merges pull requests: GitHub is asked again soon.
                crate::chat_pr::nudge(engine, agent.project_id);
            }
            _ => {}
        }
        // The chat's own agent writing is a turn under way, whoever started it (a background
        // task that finished starts one too); a helper's lines say nothing about the turn.
        let own = event.parent().is_none() && (event.partial() || event.finishes());
        let (changed, leaves) = {
            let mut turn = turn_of(agent);
            if matches!(event, Event::Done { .. }) {
                let ended = turn.end();
                // Whatever starts the next turn, it runs at the chat's own effort.
                if let Some(pace) = pace(agent, &mut turn, false) {
                    let _ = send(agent, pace, None, None);
                }
                // Its model changed during a turn now over: this one, or one since.
                let number = turn.number;
                (ended.is_some(), turn.leave_after.take_if(|after| *after <= number).is_some())
            } else {
                (own && turn.begin().is_some(), false)
            }
        };
        let (asks, done) = (matches!(event, Event::Ask { .. }), matches!(event, Event::Done { .. }));
        let went_well = matches!(event, Event::Done { ok: true, .. });
        // The turn that begins with a piece is said at once, so that piece is too.
        if event.partial() && !changed {
            gather(pieces, event);
            continue;
        }
        if !stored(engine, agent, pieces, Some(event)) {
            return;
        }
        if done {
            // What the turn came to, for the chats after this one.
            crate::past::turn_ended(engine, agent.session_id);
            // A part of a job split over chats may be done with it.
            crate::split::turn_ended(engine, agent.session_id, went_well);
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
        let mut turn = turn_of(&agent);
        let working = turn.working();
        turn.leave_after = working.then_some(turn.number);
        working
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

/// Whether the person already allowed this very call, after its ask was set aside: spent by it.
fn passes(engine: &Engine, session_id: Id, asked: &Asked) -> bool {
    let mut passes = lock(&engine.chats.passes);
    let Some(given) = passes.get_mut(&session_id) else { return false };
    let Some(at) = given.iter().position(|one| one.same(asked)) else { return false };
    given.remove(at);
    true
}

/// Give the person [`crate::hooks::HOLD_WAIT_S`] to answer an ask, then set it aside.
fn wait_on(engine: &Arc<Engine>, agent: &Arc<Agent>, ask: &str) {
    let wait = match engine.chats.ask_wait_ms.load(Ordering::Relaxed) {
        0 => Duration::from_secs(crate::hooks::HOLD_WAIT_S.into()),
        ms => Duration::from_millis(ms),
    };
    let (engine, agent, ask) = (Arc::downgrade(engine), Arc::downgrade(agent), ask.to_string());
    let started = std::thread::Builder::new().name("chat-ask-wait".into()).spawn(move || {
        std::thread::sleep(wait);
        if let (Some(engine), Some(agent)) = (engine.upgrade(), agent.upgrade()) {
            set_aside(&engine, &agent, &ask);
        }
    });
    if let Err(error) = started {
        tracing::warn!(%error, "an ask waits for its answer without a limit");
    }
}

/// An ask nobody answered in time no longer holds its agent: it is told the call has not run and
/// goes on. The card stays, and its answer reaches the agent as mail ([`answer_aside`]).
fn set_aside(engine: &Engine, agent: &Agent, ask: &str) {
    let key = (agent.session_id, ask.to_string());
    let Some(asked) = turn_of(agent).asks.get(ask).cloned() else { return };
    // There before it leaves the turn's asks: an answer given now finds it in one or the other.
    lock(&engine.chats.aside).insert(key.clone(), asked);
    let kept = with_db(engine, |db| db.set_aside(agent.session_id, ask)).unwrap_or(false);
    if !kept || turn_of(agent).asks.remove(ask).is_none() {
        lock(&engine.chats.aside).remove(&key);
        return;
    }
    let line = json!({"type": "control_response", "response": {"subtype": "success", "request_id": ask, "response": {"behavior": "deny", "message": AWAY}}});
    let _ = send(agent, format!("{line}\n"), None, None);
    emit_changed(engine, agent.session_id);
}

/// The person's answer to an ask that was set aside: closed in the chat, and what to mail its
/// agent. `None` when no such ask waits. A yes lets that same call through once, unasked.
pub(crate) fn answer_aside(engine: &Engine, session_id: Id, name: &str, ask: &str, allow: bool, reason: Option<&str>) -> Option<String> {
    let waits = with_db(engine, |db| db.asks(session_id, ASIDE)).unwrap_or_default();
    if !waits.iter().any(|one| one == ask) {
        return None;
    }
    let asked = lock(&engine.chats.aside).remove(&(session_id, ask.to_string()));
    let reason = reason.map(str::trim).filter(|r| !r.is_empty());
    if !answered(engine, session_id, name, ask, allow, reason) {
        return None;
    }
    let what = asked.as_ref().map_or_else(|| "what you asked about earlier".to_string(), |asked| {
        let said = asked.input["command"].as_str().map_or_else(|| relay_chat::summary(&asked.tool, &asked.input), str::to_string);
        format!("the {} call you asked about earlier: {}", asked.tool, relay_chat::cut(&said, 600).0)
    });
    Some(match (allow, reason) {
        (true, _) => {
            if let Some(asked) = asked {
                lock(&engine.chats.passes).entry(session_id).or_default().push(asked);
            }
            format!("The person allowed {what}\nIf it is still needed, make that same call again: it goes through once.")
        }
        (false, Some(reason)) => format!("The person said no to {what}\nThey said: {reason}"),
        (false, None) => format!("The person said no to {what}\nGo on without it."),
    })
}

/// What Claude asked and nobody answered is answered no: its turn is over, or it is gone. `all`:
/// every ask of Claude's the chat holds, for the agent the chat runs now; else this agent's own,
/// since another may have taken its place and asked its own.
fn unanswered(engine: &Engine, agent: &Agent, all: bool) {
    let own: Vec<String> = turn_of(agent).asks.drain().map(|(ask, _)| ask).collect();
    // Claude still waits on each of its own (a helper's outlives the turn): it is told no, as
    // the chat says, or that helper waits for good, and `chat.answer` no longer finds it.
    for ask in &own {
        let line = json!({"type": "control_response", "response": {"subtype": "success", "request_id": ask, "response": {"behavior": "deny", "message": UNANSWERED}}});
        let _ = send(agent, format!("{line}\n"), None, None);
    }
    let asks = if all { with_db(engine, |db| db.asks(agent.session_id, "agent")).unwrap_or_default() } else { own };
    for ask in asks {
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
    // Its writer goes with it: what still waits for it fails, and says so.
    lock(&agent.stdin).take();
    let (ours, succeeded) = {
        let mut live = lock(&engine.chats.live);
        let ours = live.get(&agent.session_id).is_some_and(|a| a.serial == agent.serial);
        if ours {
            live.remove(&agent.session_id);
        }
        (ours, !ours && live.contains_key(&agent.session_id))
    };
    let closing = *lock(&agent.closing);
    crate::undo::turn_ends(engine, agent.session_id);
    let unheard = lock(&agent.unheard).take();
    let lost = ours && closing.is_none() && (agent.lost.load(Ordering::SeqCst) || (unheard.is_some() && conversation_gone(stderr)));
    // Another agent took its place (the person wrote again just after a park): the chat, its
    // asks, its log and its session's row are that one's now. Its own asks alone are answered;
    // an end said now would read as the new agent's, and its asks would be answered no.
    if succeeded {
        if closing != Some(RESTART) {
            unanswered(engine, agent, false);
        }
        return;
    }
    // An engine that is stopping said so for every chat at once ([`shutdown`]); one that left
    // for another model, or whose start failed, says nothing.
    if !lost && !matches!(closing, Some(RESTART | SWITCH | ABANDONED)) {
        // No agent runs for the chat now: whatever of Claude's it holds waits on nobody.
        unanswered(engine, agent, true);
        let detail = if closing.is_some() { None } else {
            stderr.lines().rev().find(|l| !l.trim().is_empty()).map(|l| relay_chat::cut(l.trim(), 300).0)
                .or_else(|| code.filter(|c| *c != 0).map(|c| format!("exit code {c}")))
        };
        record(engine, agent.session_id, &agent.name, &Event::Ended { why: closing.unwrap_or("exited").into(), detail });
    }
    // Its log holds everything this chat was told of: a later read of it starts after here.
    let reference = session_of(engine, agent.session_id).and_then(|s| s.provider_ref);
    let log = reference.as_deref().and_then(|r| crate::transcript::locate(Provider::Claude, r, Path::new(&agent.worktree)).map(|path| (r, path)));
    // Not live first: where the log ends is said of a chat no agent runs for alone.
    let _ = with_db(engine, |db| {
        if ours {
            db.set_live(agent.session_id, false)?;
        }
        if let Some((reference, size)) = log.and_then(|(r, path)| Some((r, std::fs::metadata(path).ok()?.len()))) {
            db.set_log(agent.session_id, reference, size)?;
        }
        Ok(())
    });
    // Left by itself: the session's row says so, as a terminal's exit does. A close, a park or
    // a shutdown wrote the row already. One whose model was unloaded is as one that left.
    if ours && (closing.is_none() || closing == Some(local::UNLOADED)) {
        crate::handlers::session::child_exited(engine, agent.req_id, agent.project_id, agent.session_id, agent.epoch, code);
    }
    if lost {
        start_anew(engine, agent, unheard.unwrap_or_default());
    } else if ours && closing.is_none() {
        // It left without a word: what it was handed goes with what the person writes next.
        left_unread(engine, agent.session_id, unheard.unwrap_or_default());
    }
    if ours {
        emit_changed(engine, agent.session_id);
    }
    // Its chat closed, parked or lost its agent: a model of this PC nothing else uses is stopped.
    if agent.local.is_some() {
        crate::local_models::released(engine);
    }
}

/// Signal the agent's whole group: it leads its own (`orphans::agent`), so its tools and its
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

/// Tell an agent to leave, saying `why` in its chat, and make sure it does: it and what it
/// started (its MCP servers, a command it left running), which may outlive it, its group whole.
fn shut(agent: &Arc<Agent>, why: &'static str) {
    lock(&agent.closing).get_or_insert(why);
    signal(agent.pid, false);
    let agent = agent.clone();
    let _ = std::thread::Builder::new().name(format!("chat-{}-close", agent.session_id)).spawn(move || {
        std::thread::sleep(CLOSE_GRACE);
        signal(agent.pid, true);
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
        let working = turn_of(&agent).working();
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
    let Some((number, first)) = turn_of(&agent).stop() else { return };
    // The turn's end then reads as the person's own act, not as something that went wrong.
    if first {
        record(engine, session_id, &agent.name, &Event::Note { kind: "stopped".into(), text: "You stopped it.".into() });
        // What it set going in the background is not stopped with it: the chat says so.
        let going: Vec<String> = crate::runs::going(engine, session_id).into_iter().map(|(id, what)| format!("{what} (run {id})")).collect();
        if !going.is_empty() {
            let text = format!("Still running in the background: {}. It goes on by itself; ask for it to be stopped if it should not.", going.join(", "));
            record(engine, session_id, &agent.name, &Event::Note { kind: "runs".into(), text });
        }
    }
    let interrupt = json!({"type": "control_request", "request_id": format!("relay-stop-{number}-{}", Uuid::new_v4().simple()), "request": {"subtype": "interrupt"}});
    // Queued behind what was written before it: an agent that does not read it is killed all the same.
    let sent = send(&agent, format!("{interrupt}\n"), None, None).is_ok();
    let weak = Arc::downgrade(engine);
    let watchdog = std::thread::Builder::new().name(format!("chat-{session_id}-stop")).spawn(move || {
        if sent {
            std::thread::sleep(STOP_GRACE);
        }
        // Still the turn it was stopped in, and still stopping: a turn the person began since
        // has another number, and one that ended is idle.
        let stuck = turn_of(&agent).is(number, Phase::Stopping);
        let Some(engine) = weak.upgrade() else { return };
        // Still this start, still that turn: it never answered the stop. Its reader records
        // the exit.
        if stuck && current(&engine, &agent) {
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
    let input = turn_of(&agent).asks.remove(ask).ok_or_else(waiting)?.input;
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
        if let Err(e) = send(&agent, format!("{line}\n"), Some("answer"), None) {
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
        unanswered(engine, agent, true);
        record(engine, agent.session_id, &agent.name, &Event::Ended { why: RESTART.into(), detail: None });
        let _ = with_db(engine, |db| db.set_live(agent.session_id, false));
    }
}

/// Mirror the guardrail's asks into the chats they were made from, and hand chats their mail: an
/// agent that asks Relay for an exception (`guardrail.request`), or whose call a guardrail holds
/// for the person's yes (`guardrail.held`), shows a card in its chat, and the person's answer
/// (`guardrail.confirm`, `guardrail.reject`) closes it. An exception's ask is `guardrail-<id>`, a
/// held call's `hold-<id>`: only the first can be allowed for longer than once. One watcher per
/// engine, from the first time `chats.db` is opened ([`with_db`]), gone with the engine. What it
/// did not hear, before it listened or when it fell behind the bus, it reads back from the store
/// ([`catch_up`]): never skipped. It only waits for the bus; nothing ticks.
pub(crate) fn watch(engine: &Arc<Engine>) {
    if engine.chats.watching.set(()).is_err() {
        return;
    }
    let weak: Weak<Engine> = Arc::downgrade(engine);
    // Listening before it reads what it missed: what comes after the read is on the bus.
    let mut events = engine.subscribe();
    let _ = std::thread::Builder::new().name("chat-watch".into()).spawn(move || {
        let Some(mut seen) = weak.upgrade().map(|engine| catch_up(&engine, None)) else { return };
        loop {
            let event = match events.blocking_recv() {
                Ok(event) => event,
                Err(tokio::sync::broadcast::error::RecvError::Lagged(_)) => {
                    let Some(engine) = weak.upgrade() else { return };
                    seen = catch_up(&engine, Some(seen));
                    continue;
                }
                Err(tokio::sync::broadcast::error::RecvError::Closed) => return,
            };
            let Some(engine) = weak.upgrade() else { return };
            on_bus(&engine, &event, &mut seen);
        }
    });
}

/// How far the watcher has heard the store's mail and holds: the newest of each it handled.
#[derive(Debug, Default, Clone, Copy)]
struct Seen {
    mail: Id,
    hold: Id,
}

/// One event the watcher heard. Only its name is read of one it does not follow: a chat's own
/// events come as lines, and are not parsed for it.
fn on_bus(engine: &Arc<Engine>, event: &crate::engine::Sent, seen: &mut Seen) {
    if event.ev == "mailbox.new" {
        seen.mail = seen.mail.max(event.payload["id"].as_i64().unwrap_or(0));
        mail_arrived(engine, &event.payload);
        return;
    }
    let held = matches!(event.ev.as_str(), "guardrail.held" | "guardrail.resolved");
    let request = match event.ev.as_str() {
        "guardrail.requested" | crate::guardrail::grants::RESOLVED_EVENT => event.payload["request_id"].as_i64(),
        "guardrail.held" | "guardrail.resolved" => event.payload["hold_id"].as_i64(),
        _ => None,
    };
    let Some(request) = request else { return };
    let ask = format!("{}-{request}", if held { "hold" } else { "guardrail" });
    let p = &event.payload;
    let live = |name: Option<&str>| name.and_then(|name| lock(&engine.chats.live).values().find(|a| a.name == name).cloned());
    if event.ev == "guardrail.held" {
        seen.hold = seen.hold.max(request);
        // An exception asked for is announced as a hold too; its card is the request's.
        if p["policy"] == crate::guardrail::grants::POLICY {
            return;
        }
        let Some(agent) = live(p["session"].as_str()) else { return };
        let gate = engine.read_store("chat.watch", |conn| Ok(crate::guardrail::frozen_envelope(conn, request, false).map(|(frozen, _)| frozen.payload).unwrap_or_default()))
            .unwrap_or_default();
        held_card(engine, &agent, request, &gate, p["message"].as_str().map(str::to_string));
    } else if event.ev == "guardrail.requested" {
        seen.hold = seen.hold.max(request);
        let Some(agent) = live(p["session"].as_str()) else { return };
        card(engine, &agent, ask, None, None, p["value"].as_str().unwrap_or_default().to_string(),
            json!({"request_id": request, "kind": p["kind"], "value": p["value"], "scope": p["scope"]}), p["reason"].as_str().map(str::to_string));
    } else if let Some(session_id) = with_db(engine, |db| db.asked_in(&ask)).ok().flatten() {
        closed_card(engine, session_id, &ask, p["state"] == "confirmed", p["reason"].as_str());
    }
}

/// A card in the agent's chat for what the guardrail asks the person, unless it shows one.
#[allow(clippy::too_many_arguments)]
fn card(engine: &Engine, agent: &Agent, ask: String, tool: Option<String>, call: Option<String>, title: String, input: Value, reason: Option<String>) {
    if with_db(engine, |db| db.ask(agent.session_id, &ask, "guardrail")).unwrap_or(false) {
        record(engine, agent.session_id, &agent.name, &Event::Ask { id: ask, source: "guardrail".into(), tool, call, title, input, reason });
        emit_changed(engine, agent.session_id);
    }
}

/// The card of a hold: what was held, as the hold keeps it (`gate`), a command or a write to a
/// file. Tied to the call that waits on it, so the chat reads as waiting for the person and the
/// card as the agent's own asks do.
fn held_card(engine: &Engine, agent: &Agent, hold: Id, gate: &Value, reason: Option<String>) {
    let (call, tool, input) = match held_call(engine, agent.session_id, gate) {
        Some((call, tool, input)) => (Some(call), tool, input),
        None => match gate["command"].as_str() {
            Some(command) => (None, "Bash".to_string(), json!({"command": command})),
            None => (None, "Write".to_string(), json!({"file_path": gate["path"]})),
        },
    };
    card(engine, agent, format!("hold-{hold}"), Some(tool), call, String::new(), input, reason);
}

/// The person answered what a card asked: it closes.
fn closed_card(engine: &Engine, session_id: Id, ask: &str, allow: bool, reason: Option<&str>) {
    let name = session_of(engine, session_id).map(|s| s.name).unwrap_or_default();
    if answered(engine, session_id, &name, ask, allow, reason) {
        emit_changed(engine, session_id);
    }
}

/// What the watcher may not have heard, read back from the store: the mail of each running
/// chat after the newest it handled, the holds and exceptions its agent waits on, every card
/// whose hold was answered meanwhile, and, the first time (`since` none), the chats of sessions
/// closed while no engine forgot them ([`forget`]). Mail and cards are handed once whoever
/// hands them first: mail is marked read as it is handed, and a card is one row per ask. The
/// store and the chats' file are each held for their own reads, never both.
fn catch_up(engine: &Arc<Engine>, since: Option<Seen>) -> Seen {
    use crate::guardrail::grants;
    enum Open { Request(Id, relay_bus::types::GuardrailException), Hold(Id, Value) }
    let agents: Vec<Arc<Agent>> = lock(&engine.chats.live).values().cloned().collect();
    let (cards, chats) = with_db(engine, |db| Ok((db.waiting("guardrail")?, if since.is_none() { db.ids()? } else { Vec::new() }))).unwrap_or_default();
    type Read = (Seen, Vec<(Id, String, bool, Option<String>)>, Vec<Id>, Vec<(Arc<Agent>, Open)>, Vec<(Arc<Agent>, Id, Id, String, String)>);
    let read_all = |conn: &Connection| -> rusqlite::Result<Read> {
        let newest = |table: &str| conn.prepare_cached(&format!("SELECT COALESCE(MAX(id), 0) FROM {table}"))?.query_row([], |r| r.get::<_, Id>(0));
        let now = Seen { mail: newest("messages")?, hold: newest("holds")? };
        // Cards whose hold is answered, or gone.
        let mut answered = Vec::new();
        for (chat, ask) in cards {
            let Some(hold) = ask.strip_prefix("hold-").or_else(|| ask.strip_prefix("guardrail-")).and_then(|id| id.parse::<Id>().ok()) else { continue };
            let state: Option<(String, Option<String>)> = conn.prepare_cached("SELECT state, json_extract(details, '$.rejection_reason') FROM holds WHERE id = ?1")?
                .query_row([hold], |r| Ok((r.get(0)?, r.get(1)?))).optional()?;
            match state {
                Some((state, _)) if state == "open" => {}
                Some((state, reason)) => answered.push((chat, ask, state == "confirmed", reason)),
                None => answered.push((chat, ask, false, None)),
            }
        }
        let closed = chats.into_iter().filter_map(|id| {
            conn.prepare_cached("SELECT state = 'closed' FROM sessions WHERE id = ?1").and_then(|mut stmt| stmt.query_row([id], |r| r.get::<_, bool>(0)).optional())
                .map(|closed| closed.unwrap_or(true).then_some(id)).transpose()
        }).collect::<rusqlite::Result<Vec<_>>>()?;
        let (mut open, mut mail) = (Vec::new(), Vec::new());
        for agent in &agents {
            let holds: Vec<(Id, String)> = conn.prepare_cached(&format!(
                "SELECT id, op FROM holds WHERE session_id = ?1 AND state = 'open' AND op IN ('guardrail.gate', '{}') AND id > ?2 ORDER BY id", grants::OP))?
                .query_map(params![agent.session_id, since.map_or(0, |seen| seen.hold)], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
            for (id, op) in holds {
                if op == grants::OP {
                    if let Ok(request) = grants::by_id(conn, id) {
                        open.push((agent.clone(), Open::Request(id, request)));
                    }
                } else if let Ok((frozen, _)) = crate::guardrail::frozen_envelope(conn, id, false) {
                    open.push((agent.clone(), Open::Hold(id, frozen.payload)));
                }
            }
            // Mail the bus may have carried past it; none from before it listened, which waits
            // for the person's next words as it always did.
            let Some(seen) = since else { continue };
            let waiting = conn.prepare_cached(
                "SELECT m.id, m.project_id, m.from_session, m.text FROM message_recipients r JOIN messages m ON m.id = r.message_id
                 WHERE r.session_id = ?1 AND r.acked_at IS NULL AND m.id > ?2 ORDER BY m.id")?
                .query_map(params![agent.session_id, seen.mail], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?)))?.collect::<rusqlite::Result<Vec<(Id, Id, String, String)>>>()?;
            mail.extend(waiting.into_iter().map(|(id, project, from, text)| (agent.clone(), id, project, from, text)));
        }
        Ok((now, answered, closed, open, mail))
    };
    let (now, answered, closed, open, mail) = match engine.read_store("chat.watch", |conn| read_all(conn).map_err(crate::engine::internal)) {
        Ok(read) => read,
        Err(error) => {
            tracing::warn!(%error, "a chat's guardrail cards and mail could not be read back");
            return since.unwrap_or_default();
        }
    };
    for id in closed {
        forget(engine, id);
    }
    for (chat, ask, allow, reason) in answered {
        closed_card(engine, chat, &ask, allow, reason.as_deref());
    }
    for (agent, open) in open {
        match open {
            Open::Request(id, request) => card(engine, &agent, format!("guardrail-{id}"), None, None, request.value.clone(),
                json!({"request_id": id, "kind": request.kind, "value": request.value, "scope": request.requested_scope}), Some(request.reason).filter(|r| !r.is_empty())),
            Open::Hold(id, gate) => held_card(engine, &agent, id, &gate, None),
        }
    }
    for (agent, id, project, from, text) in mail {
        if agent.name != from {
            hand_mail(engine, &agent, id, project, &from, &text);
        }
    }
    let since = since.unwrap_or(now);
    Seen { mail: since.mail.max(now.mail), hold: since.hold.max(now.hold) }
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
    read_log(engine, session.id, &session.name, reference, &path);
}

/// [`sync`] from the log at `path`, Claude's conversation `reference`.
fn read_log(engine: &Engine, id: Id, name: &str, reference: &str, path: &Path) {
    let Ok(size) = std::fs::metadata(path).map(|m| m.len()) else { return };
    let kept = with_db(engine, |db| db.kept(id)).ok().flatten().unwrap_or_default();
    let same = kept.log_ref.as_deref() == Some(reference);
    if same && kept.log_bytes == size {
        return;
    }
    let on = same && kept.log_bytes < size;
    let from = if on { kept.log_bytes } else { 0 };
    // Read on from where the chat holds the log to, every record is new, though its time is no
    // later than the last one's (a log's records are not in order of time): a long log cut short
    // between slices reads on there. Otherwise records no newer than the chat's last event are
    // in it already, from the stream or from an earlier read: a log is never written by a
    // terminal and a chat at once.
    let after = (!(on && kept.log_exact) && kept.last_seq > 0).then(|| kept.updated_at.clone());
    let Ok((events, read_to)) = logged(path, from, after.as_deref()) else { return };
    // Stored a slice at a time, each saying how far the log was read with it: the chats' file is
    // held for one slice's write, and a log of hours does not hold every request that waits on
    // it. Each slice goes in only if the chat still holds the log as the slice before left it,
    // and was not forgotten meanwhile (a session closed as it was read): it would be made again.
    let mut read = (kept.log_ref, kept.log_bytes);
    let mut rest = events.as_slice();
    let now = crate::time::now();
    loop {
        let (slice, more) = rest.split_at(slice_end(rest));
        let last = more.is_empty();
        let to = if last { read_to } else { slice.last().map_or(read.1, |logged| logged.end) };
        let stored = with_db(engine, |db| {
            if lock(&engine.chats.forgotten).contains(&id) {
                return Ok(false);
            }
            db.import(id, slice, (reference, to), (read.0.as_deref(), read.1), last, &now)
        });
        match stored {
            Ok(true) if !last => {
                read = (Some(reference.to_string()), to);
                rest = more;
                std::thread::sleep(BETWEEN_SLICES);
            }
            // Read in, or another reading came first and reads it in.
            Ok(_) => return,
            Err(e) => {
                tracing::warn!(session = %name, "reading a session's log into its chat failed: {}", e.message);
                return;
            }
        }
    }
}

/// Where the first slice of `events` to store at once ends: some [`SLICE`] events, and the rest
/// of the last one's record, so a slice ends where the log can be read on from.
fn slice_end(events: &[Logged]) -> usize {
    let Some(last) = events.get(SLICE.min(events.len()).saturating_sub(1)) else { return 0 };
    events.iter().position(|logged| logged.end > last.end).unwrap_or(events.len())
}

/// The events of a provider log from byte `from` on, each with its record's time and its text as
/// kept ([`Logged`]), leaving out records not after `after`; and the byte after the last whole
/// line read. With nothing locked: it parses and writes down what the file is then only stored.
fn logged(path: &Path, from: u64, after: Option<&str>) -> std::io::Result<(Vec<Logged>, u64)> {
    let mut events = Vec::new();
    let read_to = each_logged(path, from, after, |_, end, at, event| {
        if let Ok(body) = body_of(&event) {
            events.push(Logged { at: at.to_string(), event, body, end });
        }
    })?;
    Ok((events, read_to))
}

/// [`logged`], an event at a time, for a reader that keeps little of a long log: `take` is given
/// the bytes its record begins and ends at, its record's time and the event.
pub fn each_logged(path: &Path, from: u64, after: Option<&str>, mut take: impl FnMut(u64, u64, &str, Event)) -> std::io::Result<u64> {
    let mut file = std::fs::File::open(path)?;
    file.seek(SeekFrom::Start(from))?;
    let mut lines = BufReader::with_capacity(256 * 1024, file);
    let (mut reader, mut read_to, mut line) = (Reader::default(), from, Vec::new());
    loop {
        line.clear();
        let n = lines.read_until(b'\n', &mut line)?;
        // A last line without its end is still being written: left for the next read.
        if n == 0 || line.last() != Some(&b'\n') {
            break;
        }
        let begins = read_to;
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
        for event in reader.logged(&record) {
            take(begins, read_to, &at, event);
        }
    }
    Ok(read_to)
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A chat's commands may run past Claude Code's 2 minutes, as a game build does, unless the
    /// person chose their own limits, which stay.
    #[test]
    fn a_chats_shell_runs_longer_than_claude_codes_default_unless_the_person_says() {
        assert_eq!(shell_limits(|_| false), [("BASH_DEFAULT_TIMEOUT_MS", "600000"), ("BASH_MAX_TIMEOUT_MS", "3600000")]);
        assert_eq!(shell_limits(|name| name == "BASH_MAX_TIMEOUT_MS"), [("BASH_DEFAULT_TIMEOUT_MS", "600000")]);
    }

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
        // Two answers whose asks start alike are two answers, and so are two turns granted.
        assert_ne!(notice_key("[Relay] The person answered \"Should I keep it?\" (ask 4): yes."), notice_key("[Relay] The person answered \"Should I bump it?\" (ask 5): no."));
        assert_ne!(notice_key("Relay: your turn on the machine has come (turn 3, build). Release it."), notice_key("Relay: your turn on the machine has come (turn 4, render). Release it."));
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

    /// A chat asleep and whether its last turn was cut off: the list's mark (`ChatView::cut`) is
    /// read from the events the same way the window reads a turn's end.
    #[test]
    fn a_turn_cut_off_mid_work_is_said_of_a_chat_asleep() {
        let db = Store::open_in_memory().unwrap();
        let at = "2026-12-15T10:00:00.000000000Z";
        let user = || Event::User { text: "go".into(), from: Who::Person, about: None, pictures: Vec::new() };
        let text = || Event::Text { parent: None, text: "Half".into() };
        let done = || Event::Done { ok: true, stop: "success".into(), error: None, ms: 1, turns: 1, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 };
        let ended = |why: &str| Event::Ended { why: why.into(), detail: None };
        // Went on its own in the middle of its work: cut.
        db.append(1, &user(), at).unwrap();
        db.append(1, &text(), at).unwrap();
        db.append(1, &Event::Ended { why: "exited".into(), detail: Some("exit code 1".into()) }, at).unwrap();
        // Relay restarted under it mid-work: cut.
        db.append(2, &user(), at).unwrap();
        db.append(2, &ended("restart"), at).unwrap();
        // Finished, then its agent parked or Relay restarted with nothing running: not cut.
        db.append(3, &user(), at).unwrap();
        db.append(3, &done(), at).unwrap();
        db.append(3, &ended("closed"), at).unwrap();
        db.append(4, &user(), at).unwrap();
        db.append(4, &done(), at).unwrap();
        db.append(4, &ended("restart"), at).unwrap();
        // Finished, then a new message whose turn was cut off: cut, for the new turn alone.
        db.append(5, &user(), at).unwrap();
        db.append(5, &done(), at).unwrap();
        db.append(5, &user(), at).unwrap();
        db.append(5, &ended("exited"), at).unwrap();
        // The person closed it mid-work: not the agent's doing, so not cut.
        db.append(6, &user(), at).unwrap();
        db.append(6, &ended("closed"), at).unwrap();
        let cut = |id| db.kept(id).unwrap().unwrap().cut;
        assert_eq!([cut(1), cut(2), cut(3), cut(4), cut(5), cut(6)], [true, true, false, false, true, false]);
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
        assert_eq!(events.iter().map(|logged| (logged.at.as_str(), logged.event.clone())).collect::<Vec<_>>(), [
            ("2026-12-01T10:00:00.100000000Z", Event::User { text: "Rename the flag".into(), from: Who::Person, about: None, pictures: Vec::new() }),
            ("2026-12-01T10:00:02.000000000Z", text("Renamed.")),
        ]);
        assert_eq!(read_to, first.len() as u64);
        // Each knows where its record ends, and is kept as it would be written down.
        assert_eq!((events[1].end, events[1].body.as_str()), (read_to, body_of(&text("Renamed.")).unwrap().as_str()));
        assert!(events[0].end < events[1].end);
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

    fn logged_at(at: &str, event: Event, end: u64) -> Logged {
        Logged { at: at.to_string(), body: body_of(&event).unwrap(), event, end }
    }

    #[test]
    fn a_log_read_into_a_chat_is_no_turn_under_way() {
        let db = Store::open_in_memory().unwrap();
        let (asked, said) = ("2026-12-01T10:00:00.100000000Z", "2026-12-01T10:00:02.000000000Z");
        let events = [logged_at(asked, Event::User { text: "Rename the flag".into(), from: Who::Person, about: None, pictures: Vec::new() }, 40), logged_at(said, text("Renamed."), 100)];
        assert!(db.import(4, &events, ("ref", 100), (None, 0), true, said).unwrap());
        // A second reading of the same log, begun before the first was stored, stores nothing.
        assert!(!db.import(4, &events, ("ref", 100), (None, 0), true, said).unwrap());
        let page = db.page(4, None, None, GET_BUDGET).unwrap();
        let stored: Vec<(i64, String, Event)> = page.events().map(|e| (e.seq, e.at.to_string(), serde_json::from_value(e.event()).unwrap())).collect();
        let screen = relay_chat::Screen::of(stored.iter().map(|(seq, at, event)| (*seq, at.as_str(), event)));
        assert!(!screen.working && screen.doing().is_none(), "a terminal's turns read as over, not as \"Working\" for good");
        assert_eq!(relay_chat::rows(&screen, "/w").len(), 2, "and the chat shows only what was said");
        // What it ends with stands in time with the log, so the next read starts after it.
        assert_eq!(db.kept(4).unwrap().unwrap().updated_at, said);
    }

    /// A long log goes in a slice at a time, each ending where its record does and saying how far
    /// the log was read; a reading that began before another stored its first slice stores none.
    #[test]
    fn a_long_log_is_read_in_slices_that_each_say_how_far_it_was_read() {
        let at = "2026-12-01T10:00:00.000000000Z";
        // Three events a record: a slice never ends inside one.
        let events: Vec<Logged> = (0..SLICE as u64 + 10).map(|n| logged_at(at, text(&format!("line {n}")), 100 * (n / 3 + 1))).collect();
        let first = slice_end(&events);
        assert!(first >= SLICE && first < events.len() && events[first - 1].end < events[first].end, "{first}");
        assert_eq!((slice_end(&events[first..]), slice_end(&[])), (events.len() - first, 0));
        let db = Store::open_in_memory().unwrap();
        let (one, two) = events.split_at(first);
        assert!(db.import(9, one, ("ref", one.last().unwrap().end), (None, 0), false, at).unwrap());
        let kept = db.kept(9).unwrap().unwrap();
        assert_eq!((kept.log_ref.as_deref(), kept.log_bytes, kept.last_seq), (Some("ref"), one.last().unwrap().end, first as i64), "no end is said before the last slice");
        // A reading that began before this one finds the log read further: it stores nothing.
        assert!(!db.import(9, &events, ("ref", 9999), (None, 0), true, at).unwrap());
        assert!(db.import(9, two, ("ref", 9999), (Some("ref"), one.last().unwrap().end), true, at).unwrap());
        let kept = db.kept(9).unwrap().unwrap();
        assert_eq!((kept.log_bytes, kept.last_seq), (9999, events.len() as i64 + 1), "and the last says the terminal's turn is over");
    }

    /// An engine whose chats have no sessions: no watcher, which takes such a chat as closed.
    fn unwatched() -> Arc<Engine> {
        let engine = Engine::new(crate::Instance::Test, crate::Store::open_memory().unwrap());
        engine.chats.watching.set(()).unwrap();
        engine
    }

    /// What a chat shows of what it holds: each person's message and text, in order.
    fn said(engine: &Engine, id: Id) -> Vec<String> {
        let page = with_db(engine, |db| db.page(id, None, None, GET_BUDGET)).unwrap();
        page.events().map(|e| e.event()).filter(|e| e["t"] == "user" || e["t"] == "text").map(|e| e["text"].as_str().unwrap_or("").to_string()).collect()
    }

    /// A long log cut short between slices reads on with every record, though one is no newer
    /// than the last read: a log's records are not in order of time. Once an agent ran for the
    /// chat and did not say where the log ended, what is no newer than the chat is left out.
    #[test]
    fn a_log_cut_short_reads_on_with_every_record() {
        let engine = unwatched();
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("log.jsonl");
        let record = |at: &str, kind: &str, content: Value| json!({"type": kind, "timestamp": at, "message": {"role": kind, "content": content}}).to_string() + "\n";
        let mut log = [
            record("2026-12-01T10:00:00.000Z", "user", json!("Rename the flag")),
            record("2026-12-01T10:00:03.000Z", "assistant", json!([{"type": "text", "text": "Renamed."}])),
            record("2026-12-01T10:00:02.000Z", "user", json!("And the docs")),
        ].concat();
        std::fs::write(&path, &log).unwrap();
        // The first slice went in, and the engine stopped before the next.
        let (events, _) = logged(&path, 0, None).unwrap();
        let first = &events[..2];
        assert!(with_db(&engine, |db| db.import(5, first, ("ref", first[1].end), (None, 0), false, &first[1].at)).unwrap());
        read_log(&engine, 5, "s", "ref", &path);
        assert_eq!(said(&engine, 5), ["Rename the flag", "Renamed.", "And the docs"]);
        // An agent runs for it: no reading goes in, and none says how far the log was read.
        let kept = || with_db(&engine, |db| db.kept(5)).unwrap().unwrap();
        let held = kept().log_bytes;
        with_db(&engine, |db| db.set_live(5, true).and_then(|()| db.set_log(5, "ref", 1))).unwrap();
        assert!(!with_db(&engine, |db| db.import(5, &events[..1], ("ref", 9), (Some("ref"), held), true, "now")).unwrap());
        assert_eq!((kept().log_bytes, kept().log_exact), (held, false));
        // It says something, and the engine stops before it says where the log ended.
        with_db(&engine, |db| db.append(5, &text("From the stream."), "2026-12-01T10:00:04.000000000Z").and_then(|_| db.set_live(5, false))).unwrap();
        log += &(record("2026-12-01T10:00:04.000Z", "assistant", json!([{"type": "text", "text": "From the stream."}])) + &record("2026-12-01T10:00:05.000Z", "user", json!("Thanks")));
        std::fs::write(&path, &log).unwrap();
        read_log(&engine, 5, "s", "ref", &path);
        assert_eq!(said(&engine, 5), ["Rename the flag", "Renamed.", "And the docs", "From the stream.", "Thanks"], "what the stream stored is not read again");
        assert!(kept().log_exact && kept().log_bytes == log.len() as u64);
    }

    /// A chat forgotten as its log was read (its session closed meanwhile) is not made again.
    #[test]
    fn a_forgotten_chat_is_not_read_into_again() {
        let engine = unwatched();
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("log.jsonl");
        std::fs::write(&path, json!({"type": "user", "timestamp": "2026-12-01T10:00:00.000Z", "message": {"role": "user", "content": "Hello"}}).to_string() + "\n").unwrap();
        forget(&engine, 6);
        read_log(&engine, 6, "s", "ref", &path);
        assert!(with_db(&engine, |db| db.kept(6)).unwrap().is_none());
        read_log(&engine, 8, "t", "ref", &path);
        assert_eq!(said(&engine, 8), ["Hello"], "another chat reads it");
    }

    #[test]
    fn a_turn_is_numbered_and_what_was_set_going_for_one_finds_another() {
        let mut turn = Turn::default();
        assert_eq!((turn.stop(), turn.end()), (None, None), "nothing to stop or end while idle");
        assert_eq!(turn.begin(), Some(1));
        assert_eq!(turn.begin(), None, "words that join a turn begin none");
        assert_eq!((turn.stop(), turn.stop()), (Some((1, true)), Some((1, false))), "said once, however often pressed");
        assert!(turn.is(1, Phase::Stopping) && turn.working);
        // The stopped turn ends by itself and the person writes again: the stop's watchdog, made
        // for turn 1, finds turn 2 at work and leaves it be.
        assert_eq!((turn.end(), turn.begin()), (Some(1), Some(2)));
        assert!(!turn.is(1, Phase::Stopping) && turn.is(2, Phase::Working));
        assert_eq!(turn.stop(), Some((2, true)), "the next turn's stop is said again");
        // What chat_local and chat_checkout set themselves is a turn begun or ended.
        turn.working = false;
        turn.sync();
        assert!(!turn.working() && turn.phase == Phase::Idle);
        turn.working = true;
        turn.sync();
        assert!(turn.is(3, Phase::Working));
    }

    #[test]
    fn a_closed_chat_is_forgotten_a_slice_at_a_time() {
        let db = Store::open_in_memory().unwrap();
        let at = "2026-12-15T00:00:00.000000000Z";
        for n in 0..25 {
            db.append(5, &text(&format!("{n}")), at).unwrap();
        }
        db.append(6, &text("another chat"), at).unwrap();
        db.ask(5, "hold-3", "guardrail").unwrap();
        assert!(db.forget(5, 10).unwrap() && db.forget(5, 10).unwrap());
        assert_eq!(db.page(5, None, None, GET_BUDGET).unwrap().events.len(), 5);
        assert!(!db.forget(5, 10).unwrap(), "the last slice takes the chat with it");
        assert!(db.kept(5).unwrap().is_none() && db.waiting("guardrail").unwrap().is_empty());
        assert_eq!((db.ids().unwrap(), db.kept(6).unwrap().unwrap().last_seq), (vec![6], 1), "another chat is left as it was");
        // Counted a slice at a time, a chat reads the same as at once.
        assert_eq!(db.finished(6, 0, 1).unwrap().len(), 1);
    }
}

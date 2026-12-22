//! What past chats came to, kept so the next one can find it (`past.search`; docs/engine/PAST.md).
//!
//! A closed chat is forgotten ([`crate::chat::forget`]) and Claude deletes its own logs after 30
//! days, so how something was solved went with them. `past.db` keeps a digest of each turn
//! (`relay_chat::past::Turn`): what was asked, what the agent reported, the files, the commits and
//! what failed. It is worked out from the chat's own events, so keeping it costs no model a token,
//! and an agent pays only for the few lines a search answers with.
//!
//! Turns come in as each ends ([`turn_ended`]), before a closed chat is forgotten, and at the
//! engine's start for whatever it missed, terminal sessions' logs among them ([`catch_up`]). All of
//! it runs on one background thread with neither the store nor the chats' file held for long.
//!
//! The file sits beside the store behind its own mutex, as `chats.db` does. A project's id is never
//! handed out twice and a restored project keeps its own, so its turns wait for it when it is
//! removed, [`GONE_DAYS`].

use crate::engine::Engine;
use relay_bus::ops::ask::{Ask, Kind, State};
use relay_bus::ops::past::{Answer, Hit, TurnOut};
use relay_bus::types::{Id, Provider, Session, SessionState};
use relay_bus::BusError;
use relay_chat::past::{Turn, Turns};
use rusqlite::{params, Connection, OptionalExtension};
use std::collections::HashSet;
use std::path::Path;
use std::sync::{mpsc, Arc, Mutex, MutexGuard, OnceLock};
use std::time::Duration;

/// The most turns kept of one project, newest first: years of work, some 40 MB.
const TURNS: i64 = 10_000;
/// How long the turns of a project that is gone are kept.
const GONE_DAYS: i64 = 60;
/// The most events read from the chats' file at once, as `chat::SLICE`.
const SLICE: usize = 1000;
/// What the first look at everything waits between two sessions, so it never holds the machine.
const BETWEEN: Duration = Duration::from_millis(5);
/// Words of a question looked up, rarest first: a pasted log has hundreds.
const TERMS: usize = 24;
/// The best by words alone, ranked again by age.
const RANKED: usize = 60;

const SCHEMA: &str = "
CREATE TABLE turn (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    project_id INTEGER NOT NULL,
    session_id INTEGER NOT NULL,
    session TEXT NOT NULL,
    title TEXT NOT NULL,
    branch TEXT NOT NULL,
    at TEXT NOT NULL,
    asked TEXT NOT NULL,
    said TEXT NOT NULL,
    along TEXT NOT NULL,
    files TEXT NOT NULL,
    commits TEXT NOT NULL,
    failed TEXT NOT NULL,
    ran TEXT NOT NULL,
    parts TEXT NOT NULL,
    personal INTEGER NOT NULL DEFAULT 0,
    UNIQUE (session_id, at)
);
CREATE INDEX turn_project ON turn(project_id, at);
CREATE VIRTUAL TABLE words USING fts5(title, asked, said, along, files, commits, failed, ran, parts,
    content='turn', content_rowid='id', tokenize=\"porter unicode61 remove_diacritics 2\");
CREATE TRIGGER turn_in AFTER INSERT ON turn BEGIN
    INSERT INTO words(rowid, title, asked, said, along, files, commits, failed, ran, parts)
    VALUES (new.id, new.title, new.asked, new.said, new.along, new.files, new.commits, new.failed, new.ran, new.parts);
END;
CREATE TRIGGER turn_out AFTER DELETE ON turn BEGIN
    INSERT INTO words(words, rowid, title, asked, said, along, files, commits, failed, ran, parts)
    VALUES ('delete', old.id, old.title, old.asked, old.said, old.along, old.files, old.commits, old.failed, old.ran, old.parts);
END;
CREATE TABLE taken (
    session_id INTEGER PRIMARY KEY,
    seq INTEGER NOT NULL DEFAULT 0,
    log_ref TEXT,
    log_bytes INTEGER NOT NULL DEFAULT 0
);
";
/// How much a word counts by where it stands, in the order of `words`' columns: a question and a
/// commit's subject say what a turn was about, a command it ran says little. Chosen on
/// `examples/past_bench.rs` (docs/perf/PAST-2026-12-21.md).
const WEIGHTS: &str = "1.0, 4.0, 2.0, 0.7, 1.0, 6.0, 1.5, 0.3, 1.0";

/// Added in version 2: the person's answers to what agents asked them (`ask.*`), kept past the
/// 30 days an ask is, and what each chat was handed of the past, so nothing is told twice. One the person
/// dropped stays as an empty row: its ask, read again, does not bring it back.
const ANSWERS: &str = "
CREATE TABLE answer (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    project_id INTEGER NOT NULL,
    ask_id INTEGER NOT NULL UNIQUE,
    session TEXT NOT NULL,
    at TEXT NOT NULL,
    asked TEXT NOT NULL,
    said TEXT NOT NULL,
    parts TEXT NOT NULL,
    dropped INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX answer_project ON answer(project_id, at);
CREATE VIRTUAL TABLE answer_words USING fts5(asked, said, parts, content='answer', content_rowid='id', tokenize=\"porter unicode61 remove_diacritics 2\");
CREATE TRIGGER answer_in AFTER INSERT ON answer BEGIN
    INSERT INTO answer_words(rowid, asked, said, parts) VALUES (new.id, new.asked, new.said, new.parts);
END;
CREATE TRIGGER answer_out AFTER DELETE ON answer BEGIN
    INSERT INTO answer_words(answer_words, rowid, asked, said, parts) VALUES ('delete', old.id, old.asked, old.said, old.parts);
END;
CREATE TRIGGER answer_over AFTER UPDATE ON answer BEGIN
    INSERT INTO answer_words(answer_words, rowid, asked, said, parts) VALUES ('delete', old.id, old.asked, old.said, old.parts);
    INSERT INTO answer_words(rowid, asked, said, parts) VALUES (new.id, new.asked, new.said, new.parts);
END;
CREATE TABLE told (session_id INTEGER NOT NULL, what TEXT NOT NULL, PRIMARY KEY (session_id, what)) WITHOUT ROWID;
";

/// How many rare words an answer and a message share before a chat is handed it unasked.
const NEAR: f64 = 1.6;

/// What a search looks through.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Among {
    Turns,
    Answers,
}

/// `past.db`.
pub struct Store {
    conn: Connection,
}

/// The engine's hold on it: the file, opened on first use, and the thread that takes turns in.
#[derive(Default)]
pub struct Hub {
    db: Mutex<Option<Store>>,
    queue: OnceLock<mpsc::Sender<Id>>,
}

/// A row as found: how well it matches, the share of the question it holds, rare words counting
/// most, and that as a count of words nothing else holds.
#[derive(Debug, Clone, PartialEq)]
pub struct Found {
    pub id: Id,
    pub score: f64,
    pub share: f64,
    pub words: f64,
}

impl Found {
    /// Whether a turn is close enough to hand an agent that did not ask: half of what the
    /// message is about and near two rare words, or, of a long message, four. On the 52
    /// questions of `examples/past_bench.rs` it hands over 18, 17 of them right.
    pub fn sure(&self) -> bool {
        self.words >= 1.9 && (self.share >= 0.5 || self.words >= 4.0)
    }
}

fn lock<T>(m: &Mutex<T>) -> MutexGuard<'_, T> {
    m.lock().unwrap_or_else(|p| p.into_inner())
}

fn sql(e: rusqlite::Error) -> BusError {
    BusError::internal(format!("past.db: {e}"))
}

impl Store {
    pub fn open(path: &Path) -> rusqlite::Result<Self> {
        let conn = Connection::open(path)?;
        conn.pragma_update(None, "journal_mode", "WAL")?;
        conn.pragma_update(None, "synchronous", "NORMAL")?;
        crate::private::private_db(path);
        Self::migrate(conn)
    }

    pub fn open_in_memory() -> rusqlite::Result<Self> {
        Self::migrate(Connection::open_in_memory()?)
    }

    fn migrate(conn: Connection) -> rusqlite::Result<Self> {
        let version: i64 = conn.pragma_query_value(None, "user_version", |row| row.get(0))?;
        if version == 0 {
            conn.execute_batch(&format!("BEGIN; {SCHEMA} PRAGMA user_version = 1; COMMIT;"))?;
        }
        if version < 2 {
            conn.execute_batch(&format!("BEGIN; {ANSWERS} PRAGMA user_version = 2; COMMIT;"))?;
        }
        Ok(Store { conn })
    }

    /// Keep `turns` of a session, and that it was read this far. One already kept (its log read
    /// again) takes the place of what was there.
    pub fn keep(&self, session: &Session, title: &str, turns: &[Turn], taken: Taken) -> rusqlite::Result<()> {
        let tx = self.conn.unchecked_transaction()?;
        for turn in turns {
            let text = |text: &str| crate::redact::text(text).into_owned();
            let (files, commits) = (turn.files.join("\n"), text(&turn.commits.join("\n")));
            let (asked, said, along) = (text(&turn.asked), text(&turn.said), text(&turn.along));
            let parts = parts(&[&asked, &said, &files, &commits]);
            tx.prepare_cached("DELETE FROM turn WHERE session_id = ?1 AND at = ?2")?.execute(params![session.id, turn.at])?;
            tx.prepare_cached(
                "INSERT INTO turn (project_id, session_id, session, title, branch, at, asked, said, along, files, commits, failed, ran, parts, personal)
                 VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15)",
            )?.execute(params![
                session.project_id, session.id, session.name, title, session.branch, turn.at, asked, said, along, files, commits,
                text(&turn.failed.join("\n")), text(&turn.ran.join("\n")), parts, turn.personal,
            ])?;
        }
        tx.prepare_cached(
            "INSERT INTO taken (session_id, seq, log_ref, log_bytes) VALUES (?1, ?2, ?3, ?4)
             ON CONFLICT(session_id) DO UPDATE SET seq = excluded.seq, log_ref = excluded.log_ref, log_bytes = excluded.log_bytes",
        )?.execute(params![session.id, taken.seq, taken.log_ref, taken.log_bytes as i64])?;
        tx.commit()
    }

    pub fn taken(&self, session: Id) -> rusqlite::Result<Taken> {
        Ok(self.conn.prepare_cached("SELECT seq, log_ref, log_bytes FROM taken WHERE session_id = ?1")?
            .query_row([session], |r| Ok(Taken { seq: r.get(0)?, log_ref: r.get(1)?, log_bytes: r.get::<_, i64>(2)?.max(0) as u64 })).optional()?.unwrap_or_default())
    }

    /// Turns kept, of `project` or of all.
    pub fn held(&self, project: Option<Id>) -> rusqlite::Result<i64> {
        self.conn.prepare_cached("SELECT COUNT(*) FROM turn WHERE ?1 IS NULL OR project_id = ?1")?.query_row([project], |r| r.get(0))
    }

    /// The oldest turns past [`TURNS`] of each project go, and those of projects not in `live`
    /// once their newest is older than `before`.
    pub fn trim(&self, live: &HashSet<Id>, before: &str) -> rusqlite::Result<()> {
        let projects: Vec<(Id, i64, String)> = self.conn.prepare("SELECT project_id, COUNT(*), MAX(at) FROM turn GROUP BY project_id")?
            .query_map([], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?)))?.collect::<Result<_, _>>()?;
        for (project, count, newest) in projects {
            if !live.contains(&project) && newest.as_str() < before {
                self.conn.execute("DELETE FROM turn WHERE project_id = ?1", [project])?;
                self.conn.execute("DELETE FROM answer WHERE project_id = ?1", [project])?;
            } else if count > TURNS {
                self.conn.execute("DELETE FROM turn WHERE id IN (SELECT id FROM turn WHERE project_id = ?1 ORDER BY at LIMIT ?2+0)", [project, count - TURNS])?;
            }
        }
        Ok(())
    }

    /// The rows of `among` that answer `question` best, of `project` or of all; turns that read the
    /// person's own data only when `personal`. Ranked by where its words stand (BM25) and a
    /// little by age, each with how much of the question it holds, rare words counting most.
    pub fn find(&self, among: Among, question: &str, project: Option<Id>, personal: bool, most: usize) -> rusqlite::Result<Vec<Found>> {
        let (table, words, weights, open) = match among {
            Among::Turns => ("turn", "words", WEIGHTS, "(?3 OR t.personal = 0)"),
            Among::Answers => ("answer", "answer_words", "2.0, 2.0, 1.0", "?3 IN (0, 1) AND t.dropped = 0"),
        };
        let kept: i64 = self.conn.prepare_cached(&format!("SELECT COUNT(*) FROM {table}"))?.query_row([], |r| r.get(0))?;
        let kept = kept as f64;
        let mut terms: Vec<(String, f64, HashSet<Id>)> = Vec::new();
        for term in terms_of(question) {
            let rows: HashSet<Id> = self.conn.prepare_cached(&format!("SELECT rowid FROM {words} WHERE {words} MATCH ?1"))?
                .query_map([format!("\"{term}\"")], |r| r.get(0))?.collect::<Result<_, _>>()?;
            let df = rows.len() as f64;
            let rare = (1.0 + (kept - df + 0.5) / (df + 0.5)).ln();
            // A word nothing here holds says the question goes past what is kept, though it may
            // only be worded otherwise.
            terms.push((term, if rows.is_empty() { rare / 3.0 } else { rare }, rows));
        }
        terms.sort_by(|a, b| b.1.total_cmp(&a.1));
        terms.truncate(TERMS);
        let whole: f64 = terms.iter().map(|(_, rare, _)| rare).sum();
        let any: Vec<String> = terms.iter().filter(|(.., rows)| !rows.is_empty()).map(|(term, ..)| format!("\"{term}\"")).collect();
        if any.is_empty() || whole <= 0.0 {
            return Ok(Vec::new());
        }
        // What a word one row alone holds counts.
        let alone = (1.0 + (kept - 0.5).max(0.1) / 1.5).ln();
        let now = crate::time::now();
        let mut found: Vec<Found> = self.conn.prepare_cached(&format!(
            "SELECT t.id, -bm25({words}, {weights}), julianday(?4) - julianday(t.at) FROM {words} JOIN {table} t ON t.id = {words}.rowid
             WHERE {words} MATCH ?1 AND (?2 IS NULL OR t.project_id = ?2) AND {open} ORDER BY 2 DESC LIMIT {RANKED}"
        ))?.query_map(params![any.join(" OR "), project, personal, now], |r| {
            let id: Id = r.get(0)?;
            let held = terms.iter().filter(|(.., rows)| rows.contains(&id)).map(|(_, rare, _)| rare).sum::<f64>();
            let days: f64 = r.get::<_, Option<f64>>(2)?.unwrap_or(0.0).max(0.0);
            Ok(Found { id, score: r.get::<_, f64>(1)? * (1.0 + 0.15 * (-days / 45.0).exp()), share: held / whole, words: held / alone })
        })?.collect::<Result<_, _>>()?;
        found.sort_by(|a, b| b.score.total_cmp(&a.score));
        found.truncate(most);
        Ok(found)
    }

    /// Those found, as a search answers them: a line of what each was asked, and the words around
    /// what matched.
    pub fn hits(&self, found: &[Found], question: &str) -> rusqlite::Result<Vec<Hit>> {
        let any = terms_of(question).iter().map(|term| format!("\"{term}\"")).collect::<Vec<_>>().join(" OR ");
        // The report's own best line, whatever else matched: a list of commands says little.
        let mut stmt = self.conn.prepare_cached(
            "SELECT t.id, t.project_id, t.session, t.title, t.branch, t.at, t.asked, t.said, t.files, t.commits, snippet(words, 2, '', '', '…', 26)
             FROM words JOIN turn t ON t.id = words.rowid WHERE words MATCH ?1 AND words.rowid = ?2",
        )?;
        found.iter().filter_map(|found| {
            stmt.query_row(params![any, found.id], |r| {
                let (said, near): (String, String) = (r.get(7)?, r.get(10)?);
                Ok(Hit {
                    id: r.get(0)?, project_id: r.get(1)?, session: r.get(2)?, title: r.get(3)?, branch: r.get(4)?, at: r.get(5)?,
                    asked: line(&r.get::<_, String>(6)?, 160),
                    said: line(if near.is_empty() { &said } else { &near }, 200),
                    files: lines(r.get(8)?), commits: lines(r.get(9)?),
                })
            }).optional().transpose()
        }).collect()
    }

    /// One turn, whole as it is kept.
    pub fn turn(&self, id: Id) -> rusqlite::Result<Option<(TurnOut, bool)>> {
        self.conn.prepare_cached("SELECT id, project_id, session, title, branch, at, asked, said, along, files, commits, failed, ran, personal FROM turn WHERE id = ?1")?
            .query_row([id], |r| Ok((TurnOut {
                id: r.get(0)?, project_id: r.get(1)?, session: r.get(2)?, title: r.get(3)?, branch: r.get(4)?, at: r.get(5)?,
                asked: r.get(6)?, said: r.get(7)?, along: r.get(8)?, files: lines(r.get(9)?), commits: lines(r.get(10)?),
                failed: lines(r.get(11)?), ran: lines(r.get(12)?),
            }, r.get(13)?))).optional()
    }
}

/// What the person answered, in and out.
impl Store {
    #[doc(hidden)]
    pub fn try_answer(&self, ask_id: Id, asked: &str, said: &str) -> rusqlite::Result<()> {
        self.answer(ask_id, &Answer { id: 0, project_id: 1, at: crate::time::now(), session: String::new(), asked: asked.into(), said: said.into() })
    }

    /// Keep the answer to `ask_id`, unless it is kept or was dropped.
    fn answer(&self, ask_id: Id, answer: &Answer) -> rusqlite::Result<()> {
        let text = |text: &str| crate::redact::text(text).into_owned();
        let (asked, said) = (text(&answer.asked), text(&answer.said));
        self.conn.prepare_cached("INSERT OR IGNORE INTO answer (project_id, ask_id, session, at, asked, said, parts) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)")?
            .execute(params![answer.project_id, ask_id, answer.session, answer.at, asked, said, parts(&[&asked, &said])])?;
        Ok(())
    }

    /// The answers of `project`, newest first, or those `found`, in that order.
    pub fn answers(&self, project: Id) -> rusqlite::Result<Vec<Answer>> {
        self.conn.prepare_cached("SELECT id, project_id, at, session, asked, said FROM answer WHERE project_id = ?1 AND dropped = 0 ORDER BY at DESC LIMIT 500")?
            .query_map([project], answer)?.collect()
    }

    pub fn answers_of(&self, found: &[Found]) -> rusqlite::Result<Vec<Answer>> {
        let mut stmt = self.conn.prepare_cached("SELECT id, project_id, at, session, asked, said FROM answer WHERE id = ?1")?;
        found.iter().map(|found| stmt.query_row([found.id], answer)).collect()
    }

    /// Drop an answer for good; its project, or none when there is no such answer.
    pub fn drop_answer(&self, id: Id) -> rusqlite::Result<Option<Id>> {
        self.conn.prepare_cached("UPDATE answer SET dropped = 1, asked = '', said = '', parts = '' WHERE id = ?1 AND dropped = 0 RETURNING project_id")?
            .query_row([id], |r| r.get(0)).optional()
    }

    /// Mark `what` as told to a session: false when it was.
    fn tell(&self, session: Id, what: &str) -> rusqlite::Result<bool> {
        Ok(self.conn.prepare_cached("INSERT OR IGNORE INTO told (session_id, what) VALUES (?1, ?2)")?.execute(params![session, what])? > 0)
    }
}

fn answer(r: &rusqlite::Row) -> rusqlite::Result<Answer> {
    Ok(Answer { id: r.get(0)?, project_id: r.get(1)?, at: r.get(2)?, session: r.get(3)?, asked: r.get(4)?, said: r.get(5)? })
}

/// What an answered ask says of what the person likes, in a line or two; `None` for one that says
/// nothing past its moment: a plain yes or no, a choice between things with no name.
fn taste(ask: &Ask) -> Option<Answer> {
    let given = ask.answer.as_ref().filter(|_| ask.state == State::Answered)?;
    let names: Vec<String> = match ask.kind {
        Kind::Question => ask.options.clone(),
        // A version with no words about it goes by its file's name.
        _ => ask.clips.iter().map(|clip| clip.label.clone().unwrap_or_else(|| Path::new(&clip.source).file_name().map(|name| name.to_string_lossy().into_owned()).unwrap_or_default())).collect(),
    };
    let quoted = |names: &mut dyn Iterator<Item = &String>| names.map(|name| format!("\"{name}\"")).collect::<Vec<_>>().join(", ");
    let mut said = match (ask.kind, given.choice) {
        (Kind::Review, _) if given.yes == Some(true) => "It looked good.".to_string(),
        (_, Some(choice)) => {
            let at = (choice as usize).checked_sub(1)?;
            let over = quoted(&mut names.iter().enumerate().filter(|(n, _)| *n != at).map(|(_, name)| name));
            format!("Chose \"{}\" over {over}.", names.get(at)?)
        }
        (Kind::Pick, None) => format!("None of {}.", quoted(&mut names.iter())),
        (Kind::Question, None) if given.note.is_some() => match given.yes {
            Some(yes) => if yes { "Yes." } else { "No." }.to_string(),
            None => String::new(),
        },
        (Kind::Question, None) => return None,
        (Kind::Review, None) => "Not yet.".to_string(),
    };
    for note in given.note.iter().chain(given.notes.iter().map(|note| &note.text)).filter(|note| !note.trim().is_empty()) {
        said.push_str(&format!(" \"{}\"", line(note, 300)));
    }
    let detail = ask.detail.as_deref().map(|detail| format!(" {}", line(detail, 200))).unwrap_or_default();
    Some(Answer {
        id: 0, project_id: ask.project_id, at: ask.answered_at.clone().unwrap_or_default(), session: ask.session.clone(),
        asked: format!("{}{detail}", line(&ask.title, 200)), said: relay_chat::cut(said.trim(), 1200).0,
    })
}

/// The person answered `ask`: what it says of what they like is kept.
pub(crate) fn answered(engine: &Engine, ask: &Ask) {
    let Some(answer) = taste(ask) else { return };
    if let Err(e) = with_db(engine, |db| db.answer(ask.id, &answer)) {
        tracing::warn!(ask = ask.id, "keeping an answer failed: {}", e.message);
    }
}

/// What a chat's agent is handed of the past with the person's words, unasked: the answers that
/// bear on them and, with a chat's first words, up to two past turns that did much the same. Only
/// what is close enough ([`Found::sure`]), each once a chat; `None` most of the time, and then it
/// costs nothing.
pub(crate) fn lead(engine: &Engine, session: &Session, text: &str) -> Option<String> {
    if terms_of(text).len() < 2 {
        return None;
    }
    let first = crate::chat::with_db(engine, |db| db.kept(session.id)).ok()?.is_none_or(|kept| kept.last_seq == 0);
    let (text, _) = relay_chat::cut(text, 4000);
    let personal = first && engine.read_store("past.lead", |conn| reads_personal(conn, session.project_id)).unwrap_or(false);
    let handed = with_db(engine, |db| {
        let mut lines = Vec::new();
        let near = db.find(Among::Answers, &text, Some(session.project_id), true, 8)?;
        for answer in db.answers_of(&near.into_iter().filter(|found| found.words >= NEAR).collect::<Vec<_>>())? {
            // Its own were told to it as they were given.
            if lines.len() < 3 && answer.session != session.name && db.tell(session.id, &format!("answer {}", answer.id))? {
                lines.push(format!("- The person, {}, asked \"{}\": {}", day(&answer.at), line(&answer.asked, 120), line(&answer.said, 240)));
            }
        }
        if first {
            let near: Vec<Found> = db.find(Among::Turns, &text, Some(session.project_id), personal, 2)?.into_iter().filter(Found::sure).collect();
            for hit in db.hits(&near, &text)?.into_iter().filter(|hit| hit.session != session.name) {
                let what = if hit.asked.is_empty() { hit.commits.first().cloned().unwrap_or_default() } else { line(&hit.asked, 120) };
                lines.push(format!("- Past turn #{}, {}, \"{what}\": {}", hit.id, day(&hit.at), hit.said));
            }
        }
        Ok(lines)
    }).ok()?;
    let turns = handed.iter().any(|line| line.starts_with("- Past turn"));
    (!handed.is_empty()).then(|| format!(
        "from this project's past, in case it bears on this; it was true then, so check.{}\n{}",
        if turns { " `data` {of: \"past\", with: {id: N}} has a turn whole." } else { "" }, handed.join("\n"),
    ))
}

/// Whether a project's agents may read the person's own data: Your data is on for it.
pub(crate) fn reads_personal(conn: &Connection, project: Id) -> Result<bool, BusError> {
    Ok(crate::plugins::enabled_ids(conn, project).map_err(crate::engine::internal)?.iter().any(|id| id == "your-data"))
}

/// How far a session was read: the last event of its chat, or the bytes of its log.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct Taken {
    pub seq: i64,
    pub log_ref: Option<String>,
    pub log_bytes: u64,
}

fn lines(text: String) -> Vec<String> {
    text.lines().map(str::to_string).collect()
}

/// `text` on one line, cut to `most` characters.
fn line(text: &str, most: usize) -> String {
    let (mut cut, longer) = relay_chat::cut(&text.split_whitespace().collect::<Vec<_>>().join(" "), most);
    if longer {
        cut.push('…');
    }
    cut
}

/// Words that say nothing of what a question is about.
const STOP: &[&str] = &[
    "a", "about", "after", "again", "all", "also", "am", "an", "and", "any", "are", "as", "at", "be", "because", "been", "before", "but", "by", "can", "could",
    "did", "do", "does", "doing", "don", "for", "from", "get", "gets", "got", "had", "has", "have", "how", "i", "if", "in", "into", "is", "it", "its", "just", "let", "like",
    "make", "makes", "me", "more", "my", "no", "not", "now", "of", "on", "one", "or", "our", "out", "please", "should", "so", "some", "than", "that", "the", "their",
    "them", "then", "there", "these", "they", "this", "to", "too", "up", "us", "use", "want", "was", "we", "were", "what", "when", "where", "which", "while", "who",
    "why", "will", "with", "would", "you", "your", "way", "thing", "things", "something", "still", "s", "t", "re", "ve", "ll",
];

/// The words of `question` worth looking up, each once: what FTS5 reads as words, and the parts of
/// a name in CamelCase beside the name.
pub fn terms_of(question: &str) -> Vec<String> {
    let mut seen = HashSet::new();
    question.split(|c: char| !c.is_alphanumeric()).filter(|word| !word.is_empty())
        .flat_map(|word| std::iter::once(word.to_lowercase()).chain(camel(word).into_iter().flatten().map(|part| part.to_lowercase())))
        // A long run of letters and digits is a hash or a key, and a number alone finds dates.
        .filter(|word| word.chars().count() > 1 && word.len() <= 40 && !word.chars().all(|c| c.is_ascii_digit()) && !STOP.contains(&word.as_str()) && seen.insert(word.clone()))
        .take(400).collect()
}

/// The parts of a name in CamelCase (`GTEnemy` is `GT`, `Enemy`); `None` for any other word.
fn camel(word: &str) -> Option<Vec<&str>> {
    let chars: Vec<(usize, char)> = word.char_indices().collect();
    let mut cuts = vec![0];
    for at in 1..chars.len() {
        let (before, here, next) = (chars[at - 1].1, chars[at].1, chars.get(at + 1).map(|c| c.1));
        if here.is_uppercase() && (before.is_lowercase() || before.is_ascii_digit() || (before.is_uppercase() && next.is_some_and(char::is_lowercase))) {
            cuts.push(chars[at].0);
        }
    }
    (cuts.len() > 1).then(|| cuts.iter().enumerate().map(|(n, from)| &word[*from..cuts.get(n + 1).copied().unwrap_or(word.len())]).collect())
}

/// The parts of every CamelCase name in `texts`, each name once.
fn parts(texts: &[&str]) -> String {
    let mut seen = HashSet::new();
    texts.iter().flat_map(|text| text.split(|c: char| !c.is_alphanumeric())).filter(|word| seen.insert(*word))
        .filter_map(camel).map(|parts| parts.join(" ")).collect::<Vec<_>>().join("\n")
}

/// Runs `f` on `past.db`, opening it beside the store on first use (in memory when the store is).
pub fn with_db<T>(engine: &Engine, f: impl FnOnce(&Store) -> rusqlite::Result<T>) -> Result<T, BusError> {
    let mut slot = lock(&engine.past.db);
    if slot.is_none() {
        let store = engine.store.path();
        let opened = if store == Path::new(":memory:") { Store::open_in_memory() } else { Store::open(&store.with_file_name("past.db")) };
        *slot = Some(opened.map_err(sql)?);
    }
    f(slot.as_ref().expect("opened above")).map_err(sql)
}

/// A turn of the chat `session_id` ended and is stored: taken in on the past's own thread.
pub(crate) fn turn_ended(engine: &Arc<Engine>, session_id: Id) {
    let queue = engine.past.queue.get_or_init(|| {
        let (send, take) = mpsc::channel::<Id>();
        let engine = Arc::downgrade(engine);
        let _ = std::thread::Builder::new().name("past".into()).spawn(move || {
            crate::background_priority();
            while let Ok(first) = take.recv() {
                let Some(engine) = engine.upgrade() else { return };
                // Several turns of one chat that ended meanwhile are one reading.
                for id in std::iter::once(first).chain(take.try_iter()).collect::<HashSet<_>>() {
                    take_in(&engine, id, false);
                }
            }
        });
        send
    });
    let _ = queue.send(session_id);
}

/// Keep what a session's chat holds since it was last read; `last` when nothing more will come,
/// its last turn as it stands too. Read from its log when no chat was ever opened of it.
pub(crate) fn take_in(engine: &Engine, session_id: Id, last: bool) {
    let session = engine.read_store("past.take", |conn| crate::sessions::by_id(conn, session_id)).ok().flatten().map(|row| row.session);
    let Some(session) = session else { return };
    // A model on this PC answers about the person's own data and does no work to find again.
    if session.provider != Provider::Claude || crate::chat::local::model_of(&session).is_some() {
        return;
    }
    let done = with_db(engine, |db| db.taken(session.id)).and_then(|taken| {
        let kept = crate::chat::with_db(engine, |db| db.kept(session.id))?;
        match kept.filter(|kept| kept.last_seq > 0) {
            Some(kept) => from_chat(engine, &session, &kept, taken, last),
            None => from_log(engine, &session, taken, last),
        }
    });
    if let Err(e) = done {
        tracing::warn!(session = %session.name, "keeping what a chat came to failed: {}", e.message);
    }
}

fn from_chat(engine: &Engine, session: &Session, kept: &crate::chat::Kept, mut taken: Taken, last: bool) -> Result<(), BusError> {
    if kept.last_seq <= taken.seq {
        return Ok(());
    }
    let (mut turns, mut ended, mut seq) = (Turns::of(&session.worktree), Vec::new(), taken.seq);
    loop {
        let news = crate::chat::with_db(engine, |db| db.finished(session.id, seq, SLICE))?;
        for (number, at, body) in &news {
            if let Ok(event) = serde_json::from_str(body) {
                ended.extend(turns.apply(*number, at, &event));
            }
            seq = *number;
        }
        if news.len() < SLICE {
            break;
        }
    }
    // The turn under way is read from its start again once it ends.
    taken.seq = turns.begun().map_or(seq, |begun| begun - 1);
    if last {
        ended.extend(turns.end());
        taken.seq = seq;
    }
    with_db(engine, |db| db.keep(session, &kept.title, &ended, taken))
}

fn from_log(engine: &Engine, session: &Session, taken: Taken, last: bool) -> Result<(), BusError> {
    let Some(reference) = session.provider_ref.as_deref() else { return Ok(()) };
    let Some(path) = crate::transcript::locate(Provider::Claude, reference, Path::new(&session.worktree)) else { return Ok(()) };
    let from = if taken.log_ref.as_deref() == Some(reference) { taken.log_bytes } else { 0 };
    if std::fs::metadata(&path).map_or(0, |meta| meta.len()) <= from {
        return Ok(());
    }
    let (mut turns, mut ended, mut title) = (Turns::of(&session.worktree), Vec::new(), None);
    let read = crate::chat::each_logged(&path, from, None, |begins, _, at, event| {
        if let (None, relay_chat::Event::User { text, .. }) = (&title, &event) {
            title = Some(crate::threads::title_from(text));
        }
        ended.extend(turns.apply(begins as i64, at, &event));
    });
    let Ok(read_to) = read else { return Ok(()) };
    let to = if last { None } else { turns.begun() }.map_or(read_to, |begun| begun as u64);
    if last {
        ended.extend(turns.end());
    }
    let title = with_db(engine, |db| db.conn.prepare_cached("SELECT title FROM turn WHERE session_id = ?1 LIMIT 1")?.query_row([session.id], |r| r.get(0)).optional())?.or(title).unwrap_or_default();
    with_db(engine, |db| db.keep(session, &title, &ended, Taken { seq: taken.seq, log_ref: Some(reference.to_string()), log_bytes: to }))
}

/// At the engine's start: every session is read as far as it goes, those closed before this was
/// kept among them while Claude still has their logs, and what is past its time goes. On a thread
/// of its own, a session at a time.
pub(crate) fn spawn(engine: &Arc<Engine>) {
    let engine = Arc::downgrade(engine);
    let _ = std::thread::Builder::new().name("past-start".into()).spawn(move || {
        crate::background_priority();
        // The window's first reads come first.
        std::thread::sleep(Duration::from_secs(20));
        if let Some(engine) = engine.upgrade() {
            catch_up(&engine);
        }
    });
}

/// [`spawn`]'s work.
#[doc(hidden)]
pub fn catch_up(engine: &Arc<Engine>) {
    let read = engine.read_store("past.start", |conn| {
        let live: HashSet<Id> = conn.prepare_cached("SELECT id FROM projects").and_then(|mut s| s.query_map([], |r| r.get(0))?.collect()).map_err(crate::engine::internal)?;
        let sessions: Vec<(Id, String)> = conn.prepare_cached("SELECT id, state FROM sessions WHERE provider = 'claude' ORDER BY id DESC")
            .and_then(|mut s| s.query_map([], |r| Ok((r.get(0)?, r.get(1)?)))?.collect()).map_err(crate::engine::internal)?;
        Ok((live, sessions))
    });
    let Ok((live, sessions)) = read else { return };
    for (id, state) in sessions {
        take_in(engine, id, crate::sessions::parse_state(&state) == SessionState::Closed);
        std::thread::sleep(BETWEEN);
    }
    for ask in crate::handlers::ask::answered_asks(engine) {
        answered(engine, &ask);
    }
    if let Err(e) = with_db(engine, |db| db.trim(&live, &crate::time::days_ago(GONE_DAYS))) {
        tracing::warn!("trimming what past chats came to failed: {}", e.message);
    }
}

/// A search's or a turn's answer in words, as an agent is given it: a third of its JSON.
pub fn words(op: &str, result: &serde_json::Value) -> Option<String> {
    match op {
        "past.search" => Some(searched(&serde_json::from_value(result.clone()).ok()?)),
        "past.get" => Some(told(&serde_json::from_value(result.clone()).ok()?)),
        _ => None,
    }
}

/// `2026-12-14T…` as `14 Dec`.
fn day(at: &str) -> String {
    const MONTHS: [&str; 12] = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
    let part = |from: usize, to: usize| at.get(from..to).and_then(|n| n.parse::<usize>().ok());
    match (part(5, 7), part(8, 10)) {
        (Some(month @ 1..=12), Some(day)) => format!("{day} {}", MONTHS[month - 1]),
        _ => at.to_string(),
    }
}

/// The first of `all`, and how many more there are.
fn some(all: &[String], most: usize) -> String {
    let more = all.len().saturating_sub(most);
    format!("{}{}", all.iter().take(most).cloned().collect::<Vec<_>>().join(", "), if more > 0 { format!(" and {more} more") } else { String::new() })
}

fn searched(out: &relay_bus::ops::past::SearchOut) -> String {
    let mut text = String::new();
    if !out.answers.is_empty() {
        text.push_str("What the person chose or said before:");
        for answer in &out.answers {
            text.push_str(&format!("\n- {}, asked \"{}\": {}", day(&answer.at), answer.asked, answer.said));
        }
        text.push_str("\n\n");
    }
    if out.hits.is_empty() {
        text.push_str(&format!("Nothing found in the {} turns kept of past chats. Other words may find it: a file, an error, a name.", out.kept));
        return text;
    }
    text.push_str("Past turns, best first. One is a lead, not today's code: check it. `with: {\"id\": N}` reads one whole.");
    for hit in &out.hits {
        text.push_str(&format!("\n\n#{} {}, \"{}\" ({})", hit.id, day(&hit.at), hit.title, hit.branch));
        for (name, value) in [("Asked", &hit.asked), ("Came to", &hit.said), ("Files", &some(&hit.files, 3)), ("Commits", &some(&hit.commits, 2))] {
            if !value.is_empty() {
                text.push_str(&format!("\n{name}: {value}"));
            }
        }
    }
    text
}

fn told(turn: &TurnOut) -> String {
    let mut text = format!("#{} {}, \"{}\" ({}, {})", turn.id, day(&turn.at), turn.title, turn.session, turn.branch);
    let listed = |all: &[String]| all.iter().map(|one| format!("\n- {one}")).collect::<String>();
    for (name, value) in [
        ("Asked", turn.asked.clone()), ("Came to", turn.said.clone()), ("Commits", listed(&turn.commits)), ("Files", some(&turn.files, 40)),
        ("Failed on the way", listed(&turn.failed)), ("Ran", listed(&turn.ran)), ("Said while working", turn.along.clone()),
    ] {
        if !value.is_empty() {
            text.push_str(&format!("\n\n{name}: {value}"));
        }
    }
    text
}

#[cfg(test)]
#[path = "past_tests.rs"]
mod tests;

//! A big job split over several chats (`chat.split`; docs/engine/SPLIT.md).
//!
//! A chat names the parts of its job, each with the files it changes. Relay refuses parts that
//! would meet in a file, says which are held by someone else, and asks the person. On a yes it starts a chat a part, each on a branch from the asking chat's last
//! commit; a part that comes after others starts from their work, joined. When all are done it joins
//! them all and tells the asking chat, once.
//!
//! No model is asked anything for this: the parts are the agent's own, and starting, watching,
//! joining and telling are the engine's. A chat that works in the project's own checkout has its
//! parts work there too, each on its own files, and nothing is joined.
//!
//! What is under way is a file a job in `splits/` beside the store, read once at the start. One thread
//! at a time moves jobs on ([`settle`]), with neither the store nor these files held while it waits
//! for git or a chat's start.

use crate::chat;
use crate::engine::{Door, Engine};
use crate::sessions;
use relay_bus::ops::ask::Ask;
use relay_bus::ops::chat::{Part, Step, StepState};
use relay_bus::types::{Id, Session};
use relay_bus::{Actor, BusError, Request};
use rusqlite::{params, Connection};
use serde::{Deserialize, Serialize};
use serde_json::json;
use std::collections::{BTreeMap, HashSet};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::{Arc, Mutex, MutexGuard};
use std::time::Duration;

/// The most parts a job has: each is a chat with an agent, a checkout and its own reading in.
pub const PARTS: usize = 8;
const TEXT: usize = 300;
const BRIEF: usize = 8000;
const FILES: usize = 40;
/// The longest a git command here runs.
const GIT_TIMEOUT: Duration = Duration::from_secs(60);

#[derive(Default)]
pub struct Hub {
    jobs: Mutex<Option<Jobs>>,
    /// Held by the one thread that moves jobs on.
    work: Mutex<()>,
}

struct Jobs {
    /// Where they are kept; none for a store in memory.
    dir: Option<PathBuf>,
    /// By the asking chat's session.
    by_chat: BTreeMap<Id, Job>,
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
struct Job {
    chat: Id,
    name: String,
    project_id: Id,
    title: String,
    ask: Id,
    /// The person said yes.
    agreed: bool,
    /// What they added to it.
    note: Option<String>,
    /// The parts work in the asking chat's own folder: the project's checkout, or none to make.
    shared: bool,
    parts: Vec<Piece>,
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
struct Piece {
    part: Part,
    #[serde(default)]
    state: Stage,
    chat: Option<Id>,
    name: Option<String>,
    branch: Option<String>,
    /// The end of what its chat reported.
    said: Option<String>,
    /// It ended a turn unfinished and was told what is missing.
    nudged: bool,
    /// The asking chat was told that this part needs it: it may finish the part itself.
    stuck: bool,
}

#[derive(Debug, Clone, Copy, Default, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
enum Stage {
    #[default]
    Waiting,
    Going,
    Done,
    /// Its chat was closed, or never started, before the part was done.
    Dropped,
}

fn lock<T>(m: &Mutex<T>) -> MutexGuard<'_, T> {
    m.lock().unwrap_or_else(|poison| poison.into_inner())
}

/// The jobs, read from disk the first time. Never held over a lock of the store.
fn with_jobs<T>(engine: &Engine, f: impl FnOnce(&mut Jobs) -> T) -> T {
    let mut held = lock(&engine.splits.jobs);
    f(held.get_or_insert_with(|| {
        let store = engine.store.path();
        let dir = (store != Path::new(":memory:")).then(|| store.with_file_name("splits"));
        let kept = dir.iter().flat_map(|dir| std::fs::read_dir(dir).into_iter().flatten().flatten())
            .filter_map(|entry| serde_json::from_slice::<Job>(&std::fs::read(entry.path()).ok()?).ok());
        Jobs { by_chat: kept.map(|job| (job.chat, job)).collect(), dir }
    }))
}

/// Keep `job` as it now stands, or let it go.
fn put(engine: &Engine, chat: Id, job: Option<Job>) {
    with_jobs(engine, |jobs| {
        let file = jobs.dir.as_ref().map(|dir| dir.join(format!("{chat}.json")));
        match job {
            Some(job) => {
                let written = file.map_or(Ok(()), |file| {
                    std::fs::create_dir_all(file.parent().unwrap_or(Path::new(".")))?;
                    let part = file.with_extension("json.part");
                    std::fs::write(&part, serde_json::to_vec(&job).map_err(std::io::Error::other)?)?;
                    std::fs::rename(&part, &file)
                });
                if let Err(error) = written {
                    tracing::warn!(chat, %error, "a split job could not be kept: it is lost if Relay restarts");
                }
                jobs.by_chat.insert(chat, job);
            }
            None => {
                if let Some(file) = file {
                    let _ = std::fs::remove_file(file);
                }
                jobs.by_chat.remove(&chat);
            }
        }
    });
}

/// [`put`] by the thread that moves a job on: one whose chat was closed meanwhile stays gone.
fn go_on(engine: &Engine, job: &Job) {
    if with_jobs(engine, |jobs| jobs.by_chat.contains_key(&job.chat)) {
        put(engine, job.chat, Some(job.clone()));
    }
}

fn job(engine: &Engine, chat: Id) -> Option<Job> {
    with_jobs(engine, |jobs| jobs.by_chat.get(&chat).cloned())
}

// ---- The parts, looked at before anyone is asked ----------------------------------------------

/// Whether `held` (a file, or a folder) takes in `path`.
fn covers(held: &str, path: &str) -> bool {
    held == path || path.strip_prefix(held.trim_end_matches('/')).is_some_and(|rest| rest.starts_with('/'))
}

/// The parts each part comes after, through the ones they come after: `parts` name only earlier ones.
fn before(parts: &[Part]) -> Vec<HashSet<usize>> {
    let mut all: Vec<HashSet<usize>> = Vec::with_capacity(parts.len());
    for part in parts {
        let direct: Vec<usize> = part.after.iter().map(|n| *n as usize - 1).collect();
        let mut set: HashSet<usize> = direct.iter().copied().collect();
        set.extend(direct.iter().flat_map(|n| all[*n].iter().copied()));
        all.push(set);
    }
    all
}

/// The parts as they are kept, or what is wrong with them: `path` cleans a path or refuses it.
pub(crate) fn checked(parts: Vec<Part>, path: impl Fn(&str) -> Result<String, BusError>) -> Result<Vec<Part>, BusError> {
    let bad = |why: String| BusError::invalid("chat.split", why);
    if !(2..=PARTS).contains(&parts.len()) {
        return Err(bad(format!("a split has 2 to {PARTS} parts: fewer, larger ones cost less to start")));
    }
    let mut out = Vec::with_capacity(parts.len());
    for (at, part) in parts.into_iter().enumerate() {
        let (n, text, brief) = (at + 1, part.text.trim().to_string(), part.brief.trim().to_string());
        if text.is_empty() || text.contains('\n') || text.chars().count() > TEXT {
            return Err(bad(format!("part {n}: `text` is one line of at most {TEXT} characters")));
        }
        if brief.is_empty() || brief.chars().count() > BRIEF {
            return Err(bad(format!("part {n}: `brief` is what its chat has to know, which has not read this one, in at most {BRIEF} characters")));
        }
        if part.files.is_empty() || part.files.len() > FILES {
            return Err(bad(format!("part {n}: `files` names the 1 to {FILES} files or folders it changes")));
        }
        if let Some(late) = part.after.iter().find(|after| **after == 0 || **after as usize >= n) {
            return Err(bad(format!("part {n} comes after part {late}: list a part after the ones it needs")));
        }
        let mut files = part.files.iter().map(|raw| path(raw)).collect::<Result<Vec<_>, _>>()?;
        files.sort_unstable();
        files.dedup();
        let mut after = part.after;
        after.sort_unstable();
        after.dedup();
        out.push(Part { text, brief, files, after });
    }
    let before = before(&out);
    let mut meet = Vec::new();
    for b in 0..out.len() {
        for a in (0..b).filter(|a| !before[b].contains(a)) {
            meet.extend(out[a].files.iter().filter(|x| out[b].files.iter().any(|y| covers(x, y) || covers(y, x))).map(|file| format!("{file} (parts {} and {})", a + 1, b + 1)));
        }
    }
    if !meet.is_empty() {
        meet.truncate(12);
        return Err(BusError::conflict("chat.split_shares", format!("parts that run at once share files: {}", meet.join(", ")))
            .with_hint("give each file to one part, put it in a part of its own that the others come `after`, or make one of the two come after the other"));
    }
    Ok(out)
}

/// Files the parts name that are not in `folder`: new ones, or a slip, which would hold nothing.
/// The place for what a map of the code's own links knows of two parts, once there is one.
pub(crate) fn new_files(folder: &Path, parts: &[Part]) -> Option<String> {
    let new: Vec<&str> = parts.iter().flat_map(|part| part.files.iter().map(String::as_str)).filter(|file| !folder.join(file).exists()).collect();
    (!new.is_empty()).then(|| format!("not there yet, so taken as new: {}{}", new.iter().take(8).copied().collect::<Vec<_>>().join(", "),
        if new.len() > 8 { format!(" and {} more", new.len() - 8) } else { String::new() }))
}

/// Whether `folder` is the project's own checkout: then the parts work in it as well.
pub(crate) fn in_primary(folder: &str, project: &str) -> bool {
    let real = |path: &str| std::fs::canonicalize(path).unwrap_or_else(|_| PathBuf::from(path));
    real(folder) == real(project)
}

/// Tracked files changed and not committed in `folder`: a part's checkout would not have them.
pub(crate) fn uncommitted(folder: &Path, untracked: bool) -> Vec<String> {
    match git(folder, &["status", "--porcelain", if untracked { "--untracked-files=normal" } else { "--untracked-files=no" }]) {
        Some((0, out)) => out.lines().filter_map(|line| line.get(3..)).map(str::to_string).collect(),
        _ => Vec::new(),
    }
}

/// Files of the parts that a chat still working holds, by whom.
pub(crate) fn held(conn: &Connection, project: Id, own: Id, parts: &[Part], now: &str) -> rusqlite::Result<Vec<String>> {
    let mut stmt = conn.prepare_cached(&format!(
        "SELECT DISTINCT c.path, c.session FROM claims c JOIN sessions s ON s.id = c.session_id
         WHERE c.project_id = ?1 AND c.session_id != ?2 AND NOT {} ORDER BY c.path",
        crate::awareness::claims_stale_sql(3),
    ))?;
    let claims = stmt.query_map(params![project, own, now], |row| Ok((row.get::<_, String>(0)?, row.get::<_, String>(1)?)))?.collect::<rusqlite::Result<Vec<_>>>()?;
    Ok(claims.into_iter().filter_map(|(path, by)| {
        let n = parts.iter().position(|part| part.files.iter().any(|file| covers(file, &path) || covers(&path, file)))?;
        Some(format!("{path} (part {}) is held by {by} now", n + 1))
    }).take(8).collect())
}

/// What the person reads before they answer.
pub(crate) fn proposal(parts: &[Part], notes: &[String], shared: bool) -> String {
    let mut out = String::new();
    for (n, part) in parts.iter().enumerate() {
        let (text, _) = relay_chat::cut(&part.text, 160);
        let more = part.files.len().saturating_sub(3);
        let files = part.files.iter().take(3).cloned().collect::<Vec<_>>().join(", ");
        let after = part.after.iter().map(u32::to_string).collect::<Vec<_>>().join(" and ");
        out.push_str(&format!("{}. {text}{} {files}{}\n", n + 1,
            if after.is_empty() { ":".to_string() } else { format!(", after {after}:") },
            if more > 0 { format!(" and {more} more") } else { String::new() }));
    }
    out.push_str(if shared { "\nThey work in this folder, each on its own files." } else { "\nEach works on a branch of its own, and this chat gets their work joined." });
    if !notes.is_empty() {
        out.push_str(&format!("\n\nWorth a look: {}.", notes.join("; ")));
    }
    // A question's detail is at most 4000 bytes.
    while out.len() > 3900 {
        let (cut, _) = relay_chat::cut(&out, out.chars().count() - 100);
        out = format!("{}…", cut.trim_end_matches('…'));
    }
    out
}

/// Keep the job `own` asked the person about (`ask`), in place of one still unanswered.
pub(crate) fn propose(engine: &Engine, own: &Session, ask: Id, shared: bool, parts: Vec<Part>) {
    let title = chat::with_db(engine, |db| db.kept(own.id)).ok().flatten().map(|kept| kept.title).unwrap_or_default();
    put(engine, own.id, Some(Job {
        chat: own.id, name: own.name.clone(), project_id: own.project_id, title, ask, shared,
        parts: parts.into_iter().map(|part| Piece { part, ..Piece::default() }).collect(), ..Job::default()
    }));
}

/// The unanswered question of `chat`'s job, to be taken back for a new one; an error when the job
/// is under way, or the chat is itself a part of one.
pub(crate) fn unanswered(engine: &Engine, chat: Id) -> Result<Option<Id>, BusError> {
    with_jobs(engine, |jobs| {
        if let Some(job) = jobs.by_chat.values().find(|job| job.agreed && job.parts.iter().any(|piece| piece.chat == Some(chat) && piece.state == Stage::Going)) {
            return Err(BusError::conflict("chat.split_part", format!("this chat is a part of {}'s job: a part is not split again", job.name))
                .with_hint(format!("do it here, or `message` {} that it is too big", job.name)));
        }
        match jobs.by_chat.get(&chat) {
            Some(job) if job.agreed => Err(BusError::conflict("chat.split_going", "the parts of this chat's last split are still under way")
                .with_hint("you are told when they are done")),
            job => Ok(job.map(|job| job.ask)),
        }
    })
}

// ---- The person's answer, and the plan --------------------------------------------------------

/// Whether `ask` is a split's.
pub(crate) fn asked(engine: &Engine, ask: Id) -> bool {
    with_jobs(engine, |jobs| jobs.by_chat.values().any(|job| job.ask == ask))
}

/// The person answered a split's question: the parts start, or it is forgotten.
pub(crate) fn answered(engine: &Arc<Engine>, ask: &Ask) {
    let given = ask.answer.as_ref();
    let yes = given.is_some_and(|given| given.choice == Some(1));
    let Some(mut found) = with_jobs(engine, |jobs| jobs.by_chat.values().find(|job| job.ask == ask.id).cloned()) else { return };
    if !yes {
        return put(engine, found.chat, None);
    }
    found.agreed = true;
    found.note = given.and_then(|given| given.note.clone()).filter(|note| !note.trim().is_empty());
    let chat = found.chat;
    put(engine, chat, Some(found));
    settle_soon(engine, chat, None);
}

/// A split's question was taken back: nothing starts.
pub(crate) fn unasked(engine: &Engine, ask: Id) {
    let chat = with_jobs(engine, |jobs| jobs.by_chat.values().find(|job| job.ask == ask && !job.agreed).map(|job| job.chat));
    if let Some(chat) = chat {
        put(engine, chat, None);
    }
}

/// `steps` with the parts of the chat's job among them, each as far as its chat is: a plan written
/// again neither loses a part nor says how far it is. A part its chat did not finish is the asking
/// chat's to mark done.
pub(crate) fn mirror(engine: &Engine, chat: Id, steps: &mut Vec<Step>) {
    let Some(job) = job(engine, chat).filter(|job| job.agreed) else { return };
    for piece in &job.parts {
        let state = match piece.state {
            Stage::Waiting | Stage::Dropped => StepState::Todo,
            Stage::Going => StepState::Doing,
            Stage::Done => StepState::Done,
        };
        let own = piece.stuck || piece.state == Stage::Dropped;
        match steps.iter_mut().find(|step| step.text == piece.part.text) {
            Some(step) if own => step.chat = None,
            Some(step) => (step.state, step.files, step.chat) = (state, Vec::new(), piece.name.clone()),
            None => steps.push(Step { text: piece.part.text.clone(), files: Vec::new(), state, chat: if own { None } else { piece.name.clone() } }),
        }
    }
}

/// The asking chat wrote its plan: a part that was left to it and is marked done is done.
pub(crate) fn planned(engine: &Arc<Engine>, chat: Id, steps: &[Step]) {
    let done = |piece: &Piece| (piece.stuck || piece.state == Stage::Dropped) && piece.state != Stage::Done && steps.iter().any(|step| step.text == piece.part.text && step.state == StepState::Done);
    let Some(job) = job(engine, chat).filter(|job| job.agreed && job.parts.iter().any(done)) else { return };
    let taken: Vec<usize> = (0..job.parts.len()).filter(|n| done(&job.parts[*n])).collect();
    let engine = engine.clone();
    spawned("split-taken", move || {
        {
            let _one = lock(&engine.splits.work);
            let Some(mut job) = self::job(&engine, chat) else { return };
            for n in taken {
                job.parts[n].state = Stage::Done;
                job.parts[n].said = Some(format!("{} did it.", job.name));
            }
            go_on(&engine, &job);
        }
        settle(&engine, chat, None);
    });
}

// ---- The parts under way ------------------------------------------------------------------------

fn spawned(name: &str, work: impl FnOnce() + Send + 'static) {
    if let Err(error) = std::thread::Builder::new().name(name.into()).spawn(work) {
        tracing::warn!(%error, "a split job could not go on");
    }
}

fn settle_soon(engine: &Arc<Engine>, chat: Id, ended: Option<Id>) {
    let engine = engine.clone();
    spawned("split", move || settle(&engine, chat, ended));
}

/// At start: jobs go on from what their chats' plans and branches say.
pub fn spawn(engine: &Arc<Engine>) {
    for chat in with_jobs(engine, |jobs| jobs.by_chat.values().filter(|job| job.agreed).map(|job| job.chat).collect::<Vec<_>>()) {
        settle_soon(engine, chat, None);
    }
}

/// A chat's turn ended. For any but a part's this is a look at a map in memory.
pub(crate) fn turn_ended(engine: &Engine, session: Id, well: bool) {
    let chat = with_jobs(engine, |jobs| jobs.by_chat.values().find(|job| job.parts.iter().any(|piece| piece.chat == Some(session) && piece.state == Stage::Going)).map(|job| job.chat));
    if let (Some(chat), true, Some(engine)) = (chat, well, engine.arc()) {
        settle_soon(&engine, chat, Some(session));
    }
}

/// A session closed: a job of its own is over (its parts are chats like any other now), and a part
/// it had not finished goes back to the chat that asked.
pub(crate) fn closed(engine: &Arc<Engine>, session: Id) {
    let (own, part) = with_jobs(engine, |jobs| (
        jobs.by_chat.contains_key(&session),
        jobs.by_chat.values().find(|job| job.parts.iter().any(|piece| piece.chat == Some(session) && piece.state == Stage::Going)).map(|job| job.chat),
    ));
    if own {
        put(engine, session, None);
    }
    if let Some(chat) = part {
        settle_soon(engine, chat, None);
    }
}

/// How a part that is going stands.
enum Stands {
    /// At work, or waiting for the person or for a run.
    Busy,
    Done(Option<String>),
    /// Its turn is over and this is missing.
    Short(String),
    Closed,
}

fn stands(engine: &Engine, job: &Job, piece: &Piece) -> Result<Stands, BusError> {
    let Some(id) = piece.chat else { return Ok(Stands::Closed) };
    let (session, steps, asks) = engine.read_store("split.stands", |conn| {
        let session = sessions::by_id(conn, id)?.map(|row| row.session).filter(|session| session.state != relay_bus::types::SessionState::Closed);
        let asks: i64 = conn.prepare_cached("SELECT COUNT(*) FROM asks WHERE session_id = ?1 AND state = 'open'").and_then(|mut stmt| stmt.query_row([id], |row| row.get(0))).map_err(crate::engine::internal)?;
        Ok((session, crate::handlers::chat::plan_of(conn, id)?.0, asks))
    })?;
    let Some(session) = session else { return Ok(Stands::Closed) };
    let waits = chat::with_db(engine, |db| db.kept(id))?.is_some_and(|kept| kept.asks > 0 || kept.cut);
    if chat::working(engine, id) || chat::checkout::making(engine, id) || asks > 0 || waits || !crate::runs::going(engine, id).is_empty() {
        return Ok(Stands::Busy);
    }
    let left = steps.iter().filter(|step| step.state != StepState::Done).count();
    // In a folder they share, what is not committed may be another part's.
    let loose = if job.shared { Vec::new() } else { uncommitted(Path::new(&session.worktree), true) };
    if left == 0 && loose.is_empty() {
        return Ok(Stands::Done(chat::last_words(engine, id)));
    }
    let mut short = Vec::new();
    if left > 0 {
        short.push(format!("{left} of the steps in your `plan` {} not marked done", if left == 1 { "is" } else { "are" }));
    }
    if !loose.is_empty() {
        short.push(format!("not committed: {}{}", loose.iter().take(6).cloned().collect::<Vec<_>>().join(", "), if loose.len() > 6 { format!(" and {} more", loose.len() - 6) } else { String::new() }));
    }
    Ok(Stands::Short(short.join("; ")))
}

/// Move `chat`'s job on as far as it goes now: see which parts are done, start those that may,
/// and tell the asking chat what is its to know. `ended` is the part whose turn just did.
fn settle(engine: &Arc<Engine>, chat: Id, ended: Option<Id>) {
    let _one = lock(&engine.splits.work);
    let Some(mut job) = job(engine, chat).filter(|job| job.agreed) else { return };
    let mut tell: Vec<String> = Vec::new();
    for n in 0..job.parts.len() {
        // A turn that ended says something of its own part alone.
        if job.parts[n].state != Stage::Going || ended.is_some_and(|ended| job.parts[n].chat != Some(ended)) {
            continue;
        }
        let stands = match stands(engine, &job, &job.parts[n]) {
            Ok(stands) => stands,
            Err(error) => {
                tracing::warn!(chat, part = n + 1, "a part could not be looked at: {}", error.message);
                continue;
            }
        };
        let after: Vec<String> = job.parts.iter().enumerate().filter(|(_, piece)| piece.part.after.contains(&(n as u32 + 1))).map(|(n, _)| (n + 1).to_string()).collect();
        let yours = format!("Do what is left of it here and mark its step done in `plan`{}.", if after.is_empty() { String::new() } else { format!(": part {} starts after it", after.join(" and ")) });
        let (own, piece) = (job.name.clone(), &mut job.parts[n]);
        let name = piece.name.clone().unwrap_or_default();
        match stands {
            Stands::Busy => {}
            Stands::Done(said) => {
                piece.state = Stage::Done;
                piece.said = said.map(|said| relay_chat::cut(said.trim(), 600).0);
            }
            Stands::Closed => {
                piece.state = Stage::Dropped;
                let branch = piece.branch.as_ref().map(|branch| format!(" What it committed is on {branch}.")).unwrap_or_default();
                tell.push(format!("Part {} (\"{}\"): its chat was closed before it was done.{branch} {yours}", n + 1, piece.part.text));
            }
            // Said at the end of a turn, once: at a start of Relay's it may have been said before.
            Stands::Short(_) if ended.is_none() || piece.stuck => {}
            Stands::Short(missing) if !piece.nudged => {
                piece.nudged = true;
                let id = piece.chat.unwrap_or_default();
                chat::tell(engine, id, &format!("[Relay] Your part reads as unfinished: {missing}. If it is done, commit and mark the steps. If you cannot go on, end by saying why: {own} is told."), true, false);
            }
            Stands::Short(missing) => {
                piece.stuck = true;
                let said = chat::last_words(engine, piece.chat.unwrap_or_default()).map(|said| format!(" It said: \"{}\"", relay_chat::cut(said.trim(), 600).0)).unwrap_or_default();
                tell.push(format!("Part {} (\"{}\") stopped unfinished in {name}: {missing}.{said} `message` {name} what it needs. Or: {yours}", n + 1, piece.part.text));
            }
        }
    }
    let row = engine.read_store("split.settle", |conn| {
        let Some(session) = sessions::by_id(conn, chat)?.map(|row| row.session) else { return Ok(None) };
        Ok(Some((crate::handlers::workspace::get_project(conn, session.project_id)?, session)))
    });
    let (project, own) = match row {
        Ok(Some(row)) => row,
        Ok(None) => return put(engine, chat, None),
        Err(error) => return tracing::warn!(chat, "a split job's chat could not be read: {}", error.message),
    };
    let repo = PathBuf::from(&project.path);
    for n in 0..job.parts.len() {
        let ready = job.parts[n].state == Stage::Waiting && job.parts[n].part.after.iter().all(|after| job.parts[*after as usize - 1].state == Stage::Done);
        if !ready {
            continue;
        }
        if let Err(why) = start(engine, &repo, &own, &mut job, n) {
            job.parts[n].state = Stage::Dropped;
            tell.push(format!("Part {} (\"{}\") could not start: {why} Do it here and mark its step done in `plan`.", n + 1, job.parts[n].part.text));
        }
        go_on(engine, &job);
    }
    let done = job.parts.iter().all(|piece| piece.state == Stage::Done);
    go_on(engine, &job);
    show(engine, &own);
    if done {
        tell.push(over(&repo, &own, &job));
        put(engine, chat, None);
    }
    if !tell.is_empty() {
        let text = format!("[Relay] {}", tell.join("\n"));
        if !chat::rouse(engine, &own, &text) {
            crate::asks::tell(engine, own.project_id, own.id, own.name.clone(), text);
        }
    }
}

/// The asking chat's plan, with its parts as they now stand.
fn show(engine: &Engine, own: &Session) {
    let shown = engine.system_write("chat.split", None, Some(own.project_id), Some(own.id), json!({}), |tx, now| {
        let (mut steps, _) = crate::handlers::chat::plan_of(tx, own.id)?;
        let before = steps.clone();
        mirror(engine, own.id, &mut steps);
        if steps == before {
            return Ok(((), Vec::new()));
        }
        crate::handlers::chat::keep_plan(tx, own.id, &steps, now)?;
        Ok(((), vec![("chat.plan.changed".to_string(), json!({"project_id": own.project_id, "session": own.name}))]))
    });
    if let Err(error) = shown {
        tracing::warn!(chat = own.id, "a split job's plan could not be written: {}", error.message);
    }
}

/// Start part `n`'s chat: its branch, its session, its plan and files, and its first words.
fn start(engine: &Arc<Engine>, repo: &Path, own: &Session, job: &mut Job, n: usize) -> Result<(), String> {
    let part = job.parts[n].part.clone();
    let after = part.after.iter().map(u32::to_string).collect::<Vec<_>>().join(" and ");
    let mut from = String::new();
    let mut branch = None;
    if !job.shared {
        let head = head(Path::new(&own.worktree)).ok_or("the last commit of this chat's branch could not be read.")?;
        let needed: Vec<(String, String)> = part.after.iter().filter_map(|after| {
            let piece = &job.parts[*after as usize - 1];
            Some((piece.branch.clone()?, format!("Join part {after}: {}", piece.part.text)))
        }).collect();
        let (commit, left) = join(repo, &head, &needed)?;
        if !after.is_empty() {
            from = format!(" Your branch begins with the work of part {after}.");
        }
        for (name, files) in left {
            from.push_str(&format!(" Merge {name} first: it conflicts in {}.", files.join(", ")));
        }
        branch = Some(new_branch(repo, &format!("relay/{}-{}", own.name, n + 1), &commit)?);
    }
    let mut ask = json!({"project_id": own.project_id, "provider": "claude", "worktree": if job.shared { "primary" } else { "new" }, "later": true, "use_api_key": own.use_api_key});
    for (key, value) in [("branch", &branch), ("model", &own.model), ("effort", &own.effort)] {
        if let Some(value) = value {
            ask[key] = json!(value);
        }
    }
    let made = as_person(engine, "session.create", ask)?;
    let (id, name) = (made["id"].as_i64().unwrap_or_default(), made["name"].as_str().unwrap_or_default().to_string());
    let piece = &mut job.parts[n];
    (piece.state, piece.chat, piece.name, piece.branch) = (Stage::Going, Some(id), Some(name.clone()), branch);
    // Kept before it is written to: a Relay that stops here does not start it twice, and a turn that
    // ends at once is known for a part's.
    go_on(engine, job);
    // Its plan and its files before its agent reads a word: the others keep off them from here on.
    engine.system_write("chat.split", None, Some(own.project_id), Some(id), json!({}), |tx, now| {
        crate::handlers::chat::keep_plan(tx, id, &[Step { text: part.text.clone(), files: part.files.clone(), ..Step::default() }], now)?;
        crate::handlers::chat::hold(tx, own.project_id, id, &name, &part.files, now)?;
        Ok(((), vec![
            ("overlap.changed".to_string(), json!({"project_id": own.project_id, "session": name, "claimed": part.files})),
            ("chat.plan.changed".to_string(), json!({"project_id": own.project_id, "session": name})),
        ]))
    }).map_err(|error| error.message)?;
    as_person(engine, "chat.write", json!({
        "session": name, "text": format!("{}\n\n{}", part.text, part.brief),
        "about": {"label": format!("Part {} of {}, from {}", n + 1, job.parts.len(), own.name), "told": told(job, n, &from)},
    }))?;
    Ok(())
}

/// What a part's agent is told with its brief.
fn told(job: &Job, n: usize, from: &str) -> String {
    let own = &job.name;
    let files = |part: &Part, most: usize| {
        let more = part.files.len().saturating_sub(most);
        format!("{}{}", part.files.iter().take(most).cloned().collect::<Vec<_>>().join(", "), if more > 0 { format!(" and {more} more") } else { String::new() })
    };
    let others = job.parts.iter().enumerate().filter(|(other, _)| *other != n)
        .map(|(other, piece)| format!("{} \"{}\" ({})", other + 1, relay_chat::cut(&piece.part.text, 60).0, files(&piece.part, 2))).collect::<Vec<_>>().join("; ");
    let commit = if job.shared {
        "You all work in this one folder and on one branch: commit only your own files (`git commit -- <files>`)".to_string()
    } else {
        "Commit on this branch".to_string()
    };
    let note = job.note.as_deref().map(|note| format!(" The person added: \"{}\".", relay_chat::cut(note.trim(), 300).0)).unwrap_or_default();
    let out = format!(
        "This is part {} of {} of the work {own} split over chats. Change only the files your plan now names.{from} The other parts: {others}. \
         For a file of theirs, or a choice that changes their work, `message` {own}. {commit}; do not push, submit or merge: {own} does that with all of it. \
         When it works: commit, mark every step of your `plan` done, and end with at most five lines for {own}: what changed, how you checked it, what is left.{note}",
        n + 1, job.parts.len(),
    );
    relay_chat::cut(&out, 2000).0
}

/// What the asking chat is told when every part is done.
fn over(repo: &Path, own: &Session, job: &Job) -> String {
    let mut out = format!("All {} parts are done", job.parts.len());
    if job.shared {
        out.push_str(", in this folder. Check the whole, then go on.");
    } else {
        let branches: Vec<(String, String)> = job.parts.iter().enumerate()
            .filter_map(|(n, piece)| Some((piece.branch.clone()?, format!("Join part {} of {}: {}", n + 1, job.parts.len(), piece.part.text)))).collect();
        match head(Path::new(&own.worktree)).ok_or_else(|| "the last commit could not be read.".to_string()).and_then(|head| join(repo, &head, &branches)) {
            Ok((commit, left)) => {
                out.push_str(&format!(" and joined: `git merge {}` brings them in", &commit[..commit.len().min(12)]));
                for (name, files) in left {
                    out.push_str(&format!(", then `git merge {name}`, which conflicts in {}", files.join(", ")));
                }
                out.push_str(". Then check the whole and go on.");
            }
            Err(why) => out.push_str(&format!(", and could not be joined for you ({why}). Merge {}, then check the whole.", branches.iter().map(|(name, _)| name.as_str()).collect::<Vec<_>>().join(", "))),
        }
    }
    for (n, piece) in job.parts.iter().enumerate() {
        out.push_str(&format!("\n{}. {} ({}): {}", n + 1, piece.part.text, piece.name.as_deref().unwrap_or("here"), piece.said.as_deref().unwrap_or("said nothing.").replace('\n', " ")));
    }
    out
}

/// One op as the person, who said yes to it: what the window would send.
fn as_person(engine: &Arc<Engine>, op: &str, payload: serde_json::Value) -> Result<serde_json::Value, String> {
    engine.dispatch(Request::new(Actor::User, op, payload), Door::InProcess).into_result().map_err(|error| error.message)
}

// ---- Git ------------------------------------------------------------------------------------------

/// Its exit code and what it wrote; none when it could not run or took too long.
fn git(dir: &Path, args: &[&str]) -> Option<(i32, String)> {
    let mut command = Command::new("git");
    command.arg("-C").arg(dir).args(args).env("GIT_TERMINAL_PROMPT", "0").env("GIT_OPTIONAL_LOCKS", "0");
    let output = crate::proc::output_with_timeout(&mut command, GIT_TIMEOUT).ok().flatten()?;
    if !output.status.success() && !output.stderr.is_empty() {
        tracing::debug!(args = ?args.first(), "git: {}", String::from_utf8_lossy(&output.stderr).trim());
    }
    Some((output.status.code()?, String::from_utf8_lossy(&output.stdout).into_owned()))
}

fn head(folder: &Path) -> Option<String> {
    git(folder, &["rev-parse", "--verify", "HEAD^{commit}"]).filter(|(code, _)| *code == 0).map(|(_, out)| out.trim().to_string())
}

type Left = Vec<(String, Vec<String>)>;

/// `from` with each branch merged into it, one after the other, as commits no checkout has: the last
/// of them, and the branches that conflict (left out, with the files they do so in).
fn join(repo: &Path, from: &str, branches: &[(String, String)]) -> Result<(String, Left), String> {
    let mut at = from.to_string();
    let mut left = Vec::new();
    for (branch, message) in branches {
        let tip = git(repo, &["rev-parse", "--verify", &format!("refs/heads/{branch}^{{commit}}")]).filter(|(code, _)| *code == 0)
            .map(|(_, out)| out.trim().to_string()).ok_or_else(|| format!("{branch} is gone."))?;
        if matches!(git(repo, &["merge-base", "--is-ancestor", &tip, &at]), Some((0, _))) {
            continue;
        }
        if matches!(git(repo, &["merge-base", "--is-ancestor", &at, &tip]), Some((0, _))) {
            at = tip;
            continue;
        }
        let (code, out) = git(repo, &["merge-tree", "--write-tree", "--name-only", "--no-messages", &at, &tip]).ok_or("git could not merge them.")?;
        let mut lines = out.lines();
        let tree = lines.next().unwrap_or_default().to_string();
        match code {
            0 => {
                let (code, commit) = git(repo, &["commit-tree", &tree, "-p", &at, "-p", &tip, "-m", message]).ok_or("git could not commit the merge.")?;
                if code != 0 {
                    return Err("git could not commit the merge.".into());
                }
                at = commit.trim().to_string();
            }
            1 => left.push((branch.clone(), lines.filter(|line| !line.is_empty()).map(str::to_string).collect())),
            // A git from before 2.38 merges nothing outside a checkout.
            _ => return Err("this git cannot merge without a checkout.".into()),
        }
    }
    Ok((at, left))
}

/// A new branch at `commit`, named `first` or, where that is taken, with a number after it.
fn new_branch(repo: &Path, first: &str, commit: &str) -> Result<String, String> {
    for n in 1..100 {
        let name = if n == 1 { first.to_string() } else { format!("{first}-{n}") };
        // Only made where there is none: the empty old value.
        if matches!(git(repo, &["update-ref", &format!("refs/heads/{name}"), commit, ""]), Some((0, _))) {
            return Ok(name);
        }
    }
    Err(format!("no branch could be made at {}.", &commit[..commit.len().min(12)]))
}

/// The state of a job, for a test.
#[doc(hidden)]
pub fn under_way(engine: &Engine, chat: Id) -> Option<usize> {
    job(engine, chat).filter(|job| job.agreed).map(|job| job.parts.iter().filter(|piece| piece.state == Stage::Done).count())
}

#[cfg(test)]
#[path = "split_tests.rs"]
mod tests;

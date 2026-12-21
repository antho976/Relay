//! What moved on the shared branch under the files a session works on, told to its agent while it
//! works (D192), and once for each version of a file.
//!
//! The base's tip is read from the refs on disk, which every checkout of a project shares: a
//! fetch, a push or a merge from any of them moves it, and where GitHub says it moved elsewhere
//! (`chat_pr`, in the query it makes anyway) it is fetched. A session is looked at ([`look`]) as
//! its turn begins, beside it, with the files the undo point has just listed; again when the base
//! moves in the middle of a turn ([`base_moved`]); and as it writes a file that moved and that it
//! had not touched before ([`writes`]), a lookup in memory. What it finds goes to the agent with
//! the answer to its next hook ([`news`]): some fifty tokens, and no call to read them. A file the
//! checkout already has as the base has it is nobody's news.

use crate::engine::Engine;
use crate::undo::files::{git, names, Reader, Was};
use relay_bus::types::Id;
use std::collections::{BTreeSet, HashMap};
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex, MutexGuard};

/// The files named in one telling; the rest are counted.
const NAMED: usize = 6;
/// The most files of a session compared in one look.
const COMPARED: usize = 40;

/// How a file that moved stands to the session's own version, worst last.
#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
enum Moved {
    /// Changed there; the session's own changes, if any, are elsewhere in it.
    Apart,
    /// The base has it no more.
    Gone,
    /// Both changed the same places.
    Meets,
    /// Both changed a file that is not text.
    Whole,
}

/// Files from a checkout's root, shared by the sessions that left the base at the same place.
type Paths = Arc<BTreeSet<String>>;

/// One file to tell of: where, the base's version of it (empty when gone), and how it stands.
type News = (String, String, Moved);

#[derive(Default)]
struct State {
    /// What changed on the base since the checkout left it.
    changed: Paths,
    /// What the session works on, as far as it was seen.
    own: BTreeSet<String>,
    told: HashMap<String, (String, Moved)>,
    news: Option<(String, Vec<News>)>,
}

#[derive(Default)]
pub struct Behind {
    sessions: Mutex<HashMap<Id, State>>,
    /// The files between two commits, for the sessions that left the base at the same place.
    between: Mutex<HashMap<(gix::ObjectId, gix::ObjectId), Paths>>,
    /// Each project's base as last seen by [`base_moved`].
    tips: Mutex<HashMap<Id, gix::ObjectId>>,
}

fn lock<T>(m: &Mutex<T>) -> MutexGuard<'_, T> {
    m.lock().unwrap_or_else(|poison| poison.into_inner())
}

/// Look at what moved under `session`, which works on `files` besides what it committed and claimed.
/// Reads git; never on a thread somebody waits for but [`writes`]'.
pub(crate) fn look(engine: &Engine, session: Id, files: BTreeSet<String>) {
    let read = engine.read_store("behind", |conn| {
        let (worktree, base) = conn.prepare_cached("SELECT s.worktree, p.base_branch FROM sessions s JOIN projects p ON p.id = s.project_id WHERE s.id = ?1 AND s.state != 'closed'")
            .and_then(|mut stmt| stmt.query_row([session], |r| Ok((r.get::<_, String>(0)?, r.get::<_, String>(1)?)))).map_err(crate::engine::internal)?;
        let claims = conn.prepare_cached("SELECT DISTINCT path FROM claims WHERE session_id = ?1")
            .and_then(|mut stmt| stmt.query_map([session], |r| r.get(0))?.collect::<rusqlite::Result<Vec<String>>>()).map_err(crate::engine::internal)?;
        Ok((PathBuf::from(worktree), base, claims))
    });
    let Ok((worktree, base, claims)) = read else { return };
    let found = compare(engine, session, &worktree, &base, &claims, files);
    if found.is_none() {
        // Nothing moved, or nothing could be read: what was still to be said no longer holds.
        if let Some(state) = lock(&engine.behind.sessions).get_mut(&session) {
            (state.changed, state.news) = (Arc::default(), None);
        }
    }
}

fn compare(engine: &Engine, session: Id, worktree: &Path, base: &str, claims: &[String], files: BTreeSet<String>) -> Option<()> {
    let repo = gix::open(worktree).ok()?;
    let head = repo.head_id().ok()?.detach();
    let (name, tip) = crate::handlers::git::freshest_base(&repo, base).ok()?;
    let common = repo.merge_base(head, tip).ok()?.detach();
    if common == tip {
        return None;
    }
    let changed = between(engine, worktree, common, tip);
    let committed = if common == head { Vec::new() } else { names(worktree, &common.to_string(), &head.to_string()) };
    let (hit, told) = {
        let mut sessions = lock(&engine.behind.sessions);
        let state = sessions.entry(session).or_default();
        state.own = files;
        state.own.extend(committed);
        state.changed = changed.clone();
        let hit: Vec<String> = changed.iter().filter(|path| state.own.contains(*path) || claims.iter().any(|held| crate::handlers::git::holds(held, path))).take(COMPARED).cloned().collect();
        (hit, state.told.clone())
    };
    let (common, tip) = (common.to_string(), tip.to_string());
    let reader = Reader::new(worktree, Path::new(""))?;
    let news: Vec<News> = hit.into_iter().filter_map(|path| {
        let theirs = reader.committed(&tip, &path);
        let version = match &theirs { Was::Committed { oid, .. } => oid.clone(), Was::Link(to) => to.clone(), _ => String::new() };
        let before = told.get(&path).filter(|(told, _)| *told == version).map(|(_, how)| *how);
        // Said, and it cannot get worse.
        if before.is_some_and(|how| how != Moved::Apart) {
            return None;
        }
        let how = stands(&reader, &common, &theirs, &path)?;
        (before != Some(how)).then_some((path, version, how))
    }).collect();
    let words = (!news.is_empty()).then(|| words(&name, &news, &titles(worktree, &common, &tip, &news)));
    if let Some(state) = lock(&engine.behind.sessions).get_mut(&session) {
        state.news = words.map(|words| (words, news));
    }
    Some(())
}

/// How the base's version of `path` stands to the one in the checkout; `None` when that has it too.
fn stands(reader: &Reader, common: &str, theirs: &Was, path: &str) -> Option<Moved> {
    let (ours, from) = (reader.now(path), reader.committed(common, path));
    if ours == *theirs || reader.same(&ours, theirs, path) {
        return None;
    }
    Some(if *theirs == Was::Absent {
        Moved::Gone
    } else if ours == from || reader.same(&ours, &from, path) || reader.with(&ours, &from, theirs, path).is_some() {
        Moved::Apart
    } else if ours == Was::Absent || reader.is_text(&ours, path) && reader.is_text(theirs, path) {
        Moved::Meets
    } else {
        Moved::Whole
    })
}

fn between(engine: &Engine, worktree: &Path, from: gix::ObjectId, to: gix::ObjectId) -> Paths {
    if let Some(known) = lock(&engine.behind.between).get(&(from, to)) {
        return known.clone();
    }
    let changed: Paths = Arc::new(names(worktree, &from.to_string(), &to.to_string()).into_iter().collect());
    let mut kept = lock(&engine.behind.between);
    // As many as there are places sessions left the base at; past that they are old ones.
    if kept.len() >= 32 {
        kept.clear();
    }
    kept.insert((from, to), changed.clone());
    changed
}

/// What the commits that moved them are called, the newest two.
fn titles(worktree: &Path, from: &str, to: &str, news: &[News]) -> Vec<String> {
    let range = format!("{from}..{to}");
    let mut args = vec!["log", "--no-merges", "--format=%s", "--max-count=2", range.as_str(), "--"];
    args.extend(news.iter().take(NAMED).map(|(path, ..)| path.as_str()));
    git(worktree, &args, None).map(|out| String::from_utf8_lossy(&out).lines().map(|line| relay_chat::cut(line, 60).0).collect()).unwrap_or_default()
}

fn words(base: &str, news: &[News], titles: &[String]) -> String {
    // What needs the agent first.
    let mut news: Vec<&News> = news.iter().collect();
    news.sort_by_key(|(.., how)| std::cmp::Reverse(*how));
    let named: Vec<String> = news.iter().take(NAMED).map(|(path, _, how)| match how {
        Moved::Apart => path.clone(),
        Moved::Gone => format!("{path} (deleted there)"),
        Moved::Meets => format!("{path} (the same places as yours)"),
        Moved::Whole => format!("{path} (not text: only one version can stay)"),
    }).collect();
    let more = if news.len() > NAMED { format!(" and {} more", news.len() - NAMED) } else { String::new() };
    let by = if titles.is_empty() { String::new() } else { format!(" (\u{201c}{}\u{201d})", titles.join("\u{201d}, \u{201c}")) };
    format!("Relay: {base} changed files you work on: {}{more}{by}. Take it in before you change them further.", named.join(", "))
}

/// `session` is about to write `path` with its own tool: when the base moved it and the session has
/// not heard, it is looked at now. One lookup in memory otherwise.
pub(crate) fn writes(engine: &Engine, session: Id, path: &str) {
    let files = {
        let sessions = lock(&engine.behind.sessions);
        let Some(state) = sessions.get(&session).filter(|state| state.changed.contains(path) && !state.own.contains(path)) else { return };
        state.own.iter().cloned().chain([path.to_string()]).collect()
    };
    look(engine, session, files);
}

/// Look again at the sessions at work in `project_id` if its base moved since the last time.
pub(crate) fn base_moved(engine: &Engine, project_id: Id, repo: &Path, base: &str) {
    let Some((_, tip)) = gix::open(repo).ok().and_then(|repo| crate::handlers::git::freshest_base(&repo, base).ok()) else { return };
    if lock(&engine.behind.tips).insert(project_id, tip) == Some(tip) {
        return;
    }
    let working = crate::undo::under_way(engine);
    if working.is_empty() {
        return;
    }
    let here: BTreeSet<Id> = engine.read_store("behind.project", |conn| {
        conn.prepare_cached("SELECT id FROM sessions WHERE project_id = ?1 AND state != 'closed'")
            .and_then(|mut stmt| stmt.query_map([project_id], |r| r.get(0))?.collect()).map_err(crate::engine::internal)
    }).unwrap_or_default();
    for (session, files) in working.into_iter().filter(|(session, _)| here.contains(session)) {
        look(engine, session, files);
    }
}

/// Whether anybody has something to hear: asked before every hook's answer.
pub(crate) fn any(engine: &Engine) -> bool {
    lock(&engine.behind.sessions).values().any(|state| state.news.is_some())
}

/// What the agent of `session` is to hear now; once.
pub(crate) fn news(engine: &Engine, session: Id) -> Option<String> {
    let mut sessions = lock(&engine.behind.sessions);
    let state = sessions.get_mut(&session)?;
    let (words, news) = state.news.take()?;
    state.told.extend(news.into_iter().map(|(path, version, how)| (path, (version, how))));
    Some(words)
}

pub(crate) fn forget(engine: &Engine, session: Id) {
    lock(&engine.behind.sessions).remove(&session);
}

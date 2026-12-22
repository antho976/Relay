//! Undo points: a checkout's files as they were before each turn of an agent, and going back there.
//!
//! When a turn begins, what differs from the checkout's commit is kept ([`files::Shot`]): copies
//! that share their blocks where the filesystem can. When it ends, what it changed is worked out and
//! a turn that changed nothing leaves no point. Both happen on a thread beside the turn, while the
//! model still reads; the turn's first tool call waits for the first to be done, if it is that quick
//! (`guardrail.gate`), so nothing is written before it was seen.
//!
//! **Going back takes out what the turns changed, and nothing else** ([`back`]). The turns since are
//! taken back one by one, newest first. A file that is as its turn left it becomes as it was before.
//! One that changed since, by the person, another session or a commit taken in from the shared
//! branch, keeps that: the turn's part alone is taken out, and where the two meet the file is left
//! as it is and said. What another session wrote in the same checkout at the same time is not
//! touched. Commits and the branch stay where they are, and the files as they were just before going
//! back are kept as a point of their own, so that can be undone too.
//!
//! What a call takes away of the person's in the project's own folder is copied before it runs, files
//! git ignores too ([`aside`]).
//!
//! Files git ignores are not seen, nor those of a repository inside this one. The points are beside
//! the store, `undo/<session id>/`: [`POINTS`] of them, for [`DAYS`], until the session closes.

pub mod aside;
pub mod files;

use crate::engine::Engine;
use files::{Kept, Moved, Reader, Shot, Was};
use relay_bus::error::BusError;
use relay_bus::ops::undo::{LeftOut, Point as View, UndoOut};
use relay_bus::types::Id;
use serde::{Deserialize, Serialize};
use std::collections::{BTreeSet, HashMap, VecDeque};
use std::path::{Path, PathBuf};
use std::sync::{Arc, Condvar, Mutex, MutexGuard};
use std::time::Duration;

/// The points kept of a session, and for how long.
const POINTS: usize = 100;
const DAYS: i64 = 7;
/// How long a tool call waits for the point before its turn. A checkout that takes longer to look
/// at than this has a point that may hold the turn's first writes, and says nothing.
const WAITS: Duration = Duration::from_secs(3);
/// The most paths a list of points names for each.
const NAMED: usize = 20;

/// A turn, or a going back, and what it changed.
#[derive(Debug, Clone, Default, Serialize, Deserialize)]
struct Point {
    n: u32,
    at: String,
    until: Option<String>,
    /// The first words of what started it.
    said: String,
    /// It is a going back, not a turn.
    back: bool,
    begin: Shot,
    end: Shot,
    moved: Moved,
    changed: BTreeSet<String>,
    /// Changed while other sessions worked in the same checkout, so not known to be this one's.
    shared: BTreeSet<String>,
}

/// The turn under way. Kept on disk too (`open`), so that one an engine stopped in the middle of
/// has a point as well ([`sweep`]).
#[derive(Debug, Clone, Default, Serialize, Deserialize)]
struct Open {
    at: String,
    said: String,
    /// `None` when the checkout could not be looked at.
    begin: Option<Shot>,
    /// A tool ran in it: without one there is nothing to look for when it ends.
    touched: bool,
    /// What it wrote with its own tools.
    wrote: BTreeSet<String>,
}

#[derive(Default)]
struct Data {
    /// Read from disk the first time.
    points: Option<Vec<Point>>,
    open: Option<Open>,
}

enum Job {
    Begin { at: String, said: String },
    End { at: String },
}

/// One session's points.
struct Track {
    session: Id,
    worktree: PathBuf,
    dir: PathBuf,
    /// What is still to be looked at, in order, and whether a thread is at it.
    jobs: Mutex<(VecDeque<Job>, bool)>,
    done: Condvar,
    data: Mutex<Data>,
}

/// The turns running now and those just over, of every session: who worked beside whom.
#[derive(Debug, Clone)]
struct Span {
    session: Id,
    worktree: PathBuf,
    at: String,
    until: Option<String>,
    wrote: BTreeSet<String>,
}

/// The undo points of one engine. Its own locks, never held with the store's.
#[derive(Default)]
pub struct Undo {
    tracks: Mutex<HashMap<Id, Arc<Track>>>,
    spans: Mutex<Vec<Span>>,
    /// What the person took back of a session's work, for its agent to be told once.
    news: Mutex<HashMap<Id, String>>,
}

fn lock<T>(m: &Mutex<T>) -> MutexGuard<'_, T> {
    m.lock().unwrap_or_else(|poison| poison.into_inner())
}

/// `undo/aside/` beside the store ([`aside`]).
pub(crate) fn aside_dir(engine: &Engine) -> Option<PathBuf> {
    root(engine).map(|root| root.join("aside"))
}

/// The retention pass's part: old copies go ([`aside::sweep`]).
pub(crate) fn sweep_aside(engine: &Engine) {
    if let Some(dir) = aside_dir(engine) {
        let gone = aside::sweep(&dir, std::time::SystemTime::now());
        if gone > 0 {
            tracing::info!(gone, "old copies of files taken away went");
        }
    }
}

/// `undo/` beside the store; none for an engine whose store is in memory.
fn root(engine: &Engine) -> Option<PathBuf> {
    let store = engine.store.path();
    (store != Path::new(":memory:")).then(|| store.with_file_name("undo"))
}

fn track(engine: &Engine, session: Id, worktree: &Path) -> Option<Arc<Track>> {
    let root = root(engine)?;
    let mut tracks = lock(&engine.undo.tracks);
    // A session moves between checkouts only when it is made: its first point says which.
    let track = tracks.entry(session).or_insert_with(|| Arc::new(Track {
        session, worktree: std::fs::canonicalize(worktree).unwrap_or_else(|_| worktree.to_path_buf()), dir: root.join(session.to_string()),
        jobs: Mutex::default(), done: Condvar::new(), data: Mutex::default(),
    }));
    Some(track.clone())
}

impl Track {
    fn kept(&self) -> PathBuf {
        self.dir.join("files")
    }

    /// The points, from disk the first time.
    fn points<'a>(&self, data: &'a mut Data) -> &'a mut Vec<Point> {
        data.points.get_or_insert_with(|| {
            let mut points: Vec<Point> = std::fs::read_dir(&self.dir).into_iter().flatten().flatten()
                .filter(|entry| entry.path().extension().is_some_and(|kind| kind == "json"))
                .filter_map(|entry| serde_json::from_slice(&std::fs::read(entry.path()).ok()?).ok()).collect();
            points.sort_by_key(|point| point.n);
            points
        })
    }

    fn save(&self, point: &Point) {
        let written = std::fs::create_dir_all(&self.dir).and_then(|()| {
            let part = self.dir.join("point.part");
            std::fs::write(&part, serde_json::to_vec(point).map_err(std::io::Error::other)?)?;
            std::fs::rename(&part, self.dir.join(format!("{}.json", point.n)))
        });
        if let Err(error) = written {
            tracing::warn!(session_id = self.session, %error, "could not keep an undo point");
        }
    }

    /// Let go of what is past [`POINTS`] and [`DAYS`], and of the copies no point names.
    fn tidy(&self, data: &mut Data) {
        let cutoff = crate::time::days_ago(DAYS);
        let points = self.points(data);
        let over = points.len().saturating_sub(POINTS).max(points.iter().take_while(|point| point.at < cutoff).count());
        if over == 0 {
            return;
        }
        for point in points.drain(..over) {
            let _ = std::fs::remove_file(self.dir.join(format!("{}.json", point.n)));
        }
        self.sweep(data);
    }

    fn sweep(&self, data: &mut Data) {
        let mut named: BTreeSet<String> = data.open.iter().filter_map(|open| open.begin.as_ref()).flat_map(Shot::copies).collect();
        named.extend(self.points(data).iter().flat_map(|point| point.begin.copies().chain(point.end.copies())));
        for entry in std::fs::read_dir(self.kept()).into_iter().flatten().flatten() {
            if !named.contains(&*entry.file_name().to_string_lossy()) {
                let _ = std::fs::remove_file(entry.path());
            }
        }
    }

    fn shoot(&self) -> Option<Shot> {
        match files::shoot(&self.worktree, &self.kept()) {
            Ok(shot) => shot,
            Err(error) => {
                tracing::debug!(session_id = self.session, %error, "no undo point: the checkout could not be looked at");
                None
            }
        }
    }

    /// Wait for what is being looked at, at most `within`; whether it was done by then.
    fn settled(&self, within: Duration) -> bool {
        let jobs = lock(&self.jobs);
        !self.done.wait_timeout_while(jobs, within, |(jobs, busy)| *busy || !jobs.is_empty()).unwrap_or_else(|poison| poison.into_inner()).1.timed_out()
    }
}

impl Shot {
    fn copies(&self) -> impl Iterator<Item = String> + '_ {
        self.files.values().filter_map(Kept::copy)
    }
}

/// The turn of `session` begins with `said`: keep its files as they are. Never waits: the
/// looking is done beside the turn.
pub(crate) fn turn_begins(engine: &Arc<Engine>, session: Id, worktree: &Path, said: &str) {
    let Some(track) = track(engine, session, worktree) else { return };
    let said = said.lines().map(str::trim).find(|line| !line.is_empty()).unwrap_or_default();
    schedule(engine, &track, Job::Begin { at: crate::time::now(), said: relay_chat::cut(said, 120).0 });
}

/// The turn of `session` is over, or its agent is gone. Said more than once, it counts once.
pub(crate) fn turn_ends(engine: &Arc<Engine>, session: Id) {
    let track = lock(&engine.undo.tracks).get(&session).cloned();
    if let Some(track) = track {
        schedule(engine, &track, Job::End { at: crate::time::now() });
    }
}

fn schedule(engine: &Arc<Engine>, track: &Arc<Track>, job: Job) {
    {
        let mut jobs = lock(&track.jobs);
        jobs.0.push_back(job);
        if std::mem::replace(&mut jobs.1, true) {
            return;
        }
    }
    let (weak, at) = (Arc::downgrade(engine), track.clone());
    let spawned = std::thread::Builder::new().name("undo".into()).spawn(move || {
        let mut began = None;
        while let Some(job) = {
            let mut jobs = lock(&at.jobs);
            let next = jobs.0.pop_front();
            jobs.1 = next.is_some();
            if next.is_none() {
                at.done.notify_all();
            }
            next
        } {
            let Some(engine) = weak.upgrade() else { continue };
            match job {
                Job::Begin { at: when, said } => {
                    // The turn before it ended without a word: what is there now is how it ended.
                    end(&engine, &at, &when);
                    let begin = at.shoot();
                    began = Some(begin.iter().flat_map(|shot| shot.files.keys().cloned()).collect());
                    begin_at(&engine, &at, Open { at: when, said, begin, touched: false, wrote: BTreeSet::new() });
                }
                Job::End { at: when } => end(&engine, &at, &when),
            }
        }
        // With nobody waiting any more: which of those files moved on the shared branch.
        if let (Some(files), Some(engine)) = (began, weak.upgrade()) {
            crate::behind::look(&engine, at.session, files);
        }
    });
    if spawned.is_err() {
        *lock(&track.jobs) = Default::default();
        track.done.notify_all();
    }
}

fn begin_at(engine: &Engine, track: &Track, open: Open) {
    {
        let mut spans = lock(&engine.undo.spans);
        // Those over before any turn now running began cannot have been beside one.
        let oldest = spans.iter().filter(|span| span.until.is_none()).map(|span| span.at.clone()).min().unwrap_or_else(|| open.at.clone());
        spans.retain(|span| span.until.as_ref().is_none_or(|until| *until >= oldest));
        spans.push(Span { session: track.session, worktree: track.worktree.clone(), at: open.at.clone(), until: None, wrote: open.wrote.clone() });
    }
    let written = std::fs::create_dir_all(&track.dir).and_then(|()| std::fs::write(track.dir.join("open"), serde_json::to_vec(&open).map_err(std::io::Error::other)?));
    if let Err(error) = written {
        tracing::debug!(session_id = track.session, %error, "a turn's beginning was not kept on disk");
    }
    lock(&track.data).open = Some(open);
}

/// A tool of `session` is about to run, writing `path` when it says one: its turn's files must have
/// been seen first. A turn nobody announced (a background task that finished) begins here.
/// Answers that path from the checkout's root, when it is in it.
pub(crate) fn before_tool(engine: &Arc<Engine>, session: Id, worktree: &Path, path: Option<&str>) -> Option<String> {
    let track = track(engine, session, worktree)?;
    let path = path.and_then(|path| {
        let path = Path::new(path);
        let whole = if path.is_absolute() { path.to_path_buf() } else { track.worktree.join(path) };
        let relative = crate::guardrail::resolve(&whole).strip_prefix(&track.worktree).ok()?.to_str()?.to_string();
        Some(relative).filter(|path| !path.is_empty())
    });
    if !track.settled(WAITS) {
        return path;
    }
    if lock(&track.data).open.is_none() {
        turn_begins(engine, session, worktree, "");
        if !track.settled(WAITS) {
            return path;
        }
    }
    if let Some(open) = lock(&track.data).open.as_mut() {
        open.touched = true;
        if let Some(path) = &path {
            open.wrote.insert(path.clone());
        }
    }
    if let Some(path) = &path {
        if let Some(span) = lock(&engine.undo.spans).iter_mut().rev().find(|span| span.session == session && span.until.is_none()) {
            span.wrote.insert(path.clone());
        }
    }
    path
}

/// The sessions of an engine whose turn runs now, each with what differed as it began and what it
/// wrote since with its own tools.
pub(crate) fn under_way(engine: &Engine) -> Vec<(Id, BTreeSet<String>)> {
    let tracks: Vec<Arc<Track>> = lock(&engine.undo.tracks).values().cloned().collect();
    tracks.iter().filter_map(|track| {
        let data = lock(&track.data);
        let open = data.open.as_ref()?;
        Some((track.session, open.begin.iter().flat_map(|shot| shot.files.keys()).chain(&open.wrote).cloned().collect()))
    }).collect()
}

/// The open turn is over at `when`: keep it when it changed something.
fn end(engine: &Engine, track: &Track, when: &str) {
    let mut data = lock(&track.data);
    let Some(open) = data.open.take() else { return };
    let _ = std::fs::remove_file(track.dir.join("open"));
    let beside: Vec<Span> = {
        let mut spans = lock(&engine.undo.spans);
        for span in spans.iter_mut().filter(|span| span.session == track.session && span.until.is_none()) {
            span.until = Some(when.to_string());
        }
        spans.iter().filter(|span| span.session != track.session && span.worktree == track.worktree && span.until.as_ref().is_none_or(|until| *until >= open.at)).cloned().collect()
    };
    let Some(begin) = open.begin.filter(|_| open.touched) else { return };
    let Some(shot) = track.shoot() else { return };
    let point = Point { at: open.at, until: Some(when.to_string()), said: open.said, begin, end: shot, ..Point::default() };
    close(track, &mut data, point, &open.wrote, &beside);
}

/// Work out what `point` changed, and keep it if that is anything. Answers its number.
fn close(track: &Track, data: &mut Data, mut point: Point, wrote: &BTreeSet<String>, beside: &[Span]) -> Option<u32> {
    if point.begin == point.end {
        return None;
    }
    let kept = track.kept();
    let reader = Reader::new(&track.worktree, &kept)?;
    point.moved = files::moved(&track.worktree, &point.begin, &point.end);
    let looked: BTreeSet<&String> = point.begin.files.keys().chain(point.end.files.keys()).chain(wrote).chain(&point.moved.own).collect();
    let changed: BTreeSet<String> = looked.into_iter()
        // Kept the same way at both ends: the same version, nothing to read.
        .filter(|path| point.begin.head != point.end.head || point.begin.files.get(*path) != point.end.files.get(*path))
        .filter(|path| {
            let (before, after) = (before(&reader, &point, path), reader.at(&point.end, path));
            before == Was::Lost || after == Was::Lost || !reader.same(&before, &after, path)
        }).cloned().collect();
    let theirs = |path: &String| beside.iter().any(|span| span.wrote.contains(path));
    (point.changed, point.shared) = changed.into_iter().partition(|path| beside.is_empty() || wrote.contains(path) && !theirs(path));
    if point.changed.is_empty() && point.shared.is_empty() {
        return None;
    }
    point.n = track.points(data).last().map_or(0, |last| last.n) + 1;
    track.save(&point);
    let n = point.n;
    track.points(data).push(point);
    track.tidy(data);
    Some(n)
}

/// `path` as it was when `point` began, with what the commits it took in since changed of it.
fn before(reader: &Reader, point: &Point, path: &str) -> Was {
    let mut was = reader.at(&point.begin, path);
    for (base, tip) in &point.moved.taken {
        let (from, to) = (reader.committed(base, path), reader.committed(tip, path));
        if from == to || reader.same(&from, &to, path) || reader.same(&was, &to, path) {
            continue;
        }
        was = if reader.same(&was, &from, path) { to } else { reader.with(&was, &from, &to, path).unwrap_or(Was::Lost) };
    }
    was
}

fn unknown(n: u32) -> BusError {
    BusError::not_found("undo.point_unknown", format!("no undo point {n} for this session")).with_hint("undo.points lists them; the last 100 of the last 7 days are kept")
}

/// The points of `session`, newest first.
pub fn points(engine: &Engine, session: Id, worktree: &Path, limit: usize) -> Vec<View> {
    let Some(track) = track(engine, session, worktree) else { return Vec::new() };
    track.settled(WAITS);
    let mut data = lock(&track.data);
    track.points(&mut data).iter().rev().take(limit).map(|point| View {
        point: point.n, kind: if point.back { "undo" } else { "turn" }.into(), at: point.at.clone(), until: point.until.clone(), said: point.said.clone(),
        files: u32::try_from(point.changed.len()).unwrap_or(u32::MAX), paths: point.changed.iter().take(NAMED).cloned().collect(),
        shared: u32::try_from(point.shared.len()).unwrap_or(u32::MAX),
    }).collect()
}

/// How `path` is once the turns from `since` on are taken out of it; why it stays as it is.
fn without(reader: &Reader, since: &[Point], path: &str, now: Was) -> Result<Was, &'static str> {
    let mut was = now;
    for point in since.iter().rev() {
        if point.shared.contains(path) {
            return Err("another session worked in this folder at the same time");
        }
        if !point.changed.contains(path) {
            continue;
        }
        let (before, after) = (before(reader, point, path), reader.at(&point.end, path));
        if before == Was::Lost || after == Was::Lost {
            return Err("it was too large to keep");
        }
        was = if reader.same(&was, &after, path) {
            before
        } else if reader.same(&was, &before, path) {
            was
        } else {
            // It changed since: only the turn's own part goes.
            reader.with(&was, &after, &before, path).ok_or("it changed since, in the same places")?
        };
    }
    Ok(was)
}

/// Take the files of `session` back to before point `n`, or only say what that would do (`look`).
/// `only` names the files it is about; all of them otherwise. `own`: the session's agent asked, in
/// the turn that is under way.
pub fn back(engine: &Arc<Engine>, session: Id, worktree: &Path, n: u32, only: Option<&[String]>, look: bool, own: bool) -> Result<UndoOut, BusError> {
    let track = track(engine, session, worktree).ok_or_else(|| unknown(n))?;
    if !track.settled(Duration::from_secs(30)) {
        return Err(BusError::unavailable("undo.busy", "the checkout is still being looked at; try again in a moment"));
    }
    let at = crate::time::now();
    if own && !look {
        // What it did so far this turn is a point like any other.
        end(engine, &track, &at);
    }
    let mut data = lock(&track.data);
    let since: Vec<Point> = track.points(&mut data).iter().filter(|point| point.n >= n).cloned().collect();
    if since.first().is_none_or(|first| first.n != n) {
        return Err(unknown(n));
    }
    let kept = track.kept();
    let failed = || BusError::unavailable("undo.checkout", format!("{} could not be read as a git checkout", track.worktree.display()));
    let reader = Reader::new(&track.worktree, &kept).ok_or_else(failed)?;
    let now = track.shoot().ok_or_else(failed)?;
    let wanted: BTreeSet<&String> = since.iter().flat_map(|point| point.changed.iter().chain(&point.shared))
        .filter(|path| only.is_none_or(|only| only.iter().any(|only| *only == **path || path.strip_prefix(only.trim_end_matches('/')).is_some_and(|rest| rest.starts_with('/'))))).collect();
    let (mut change, mut left, mut merged) = (Vec::new(), Vec::new(), Vec::new());
    for path in wanted {
        let is = reader.at(&now, path);
        match without(&reader, &since, path, is.clone()) {
            Ok(was) if reader.same(&is, &was, path) || is == was => {}
            Ok(was) => {
                if matches!(was, Was::Text { .. }) {
                    merged.push(path.clone());
                }
                change.push((path.clone(), was));
            }
            Err(why) => left.push(LeftOut { path: path.clone(), why: why.into() }),
        }
    }
    let first = &since[0];
    let mut out = UndoOut { point: n, said: first.said.clone(), files: Vec::new(), merged, left, undo: None };
    if look || change.is_empty() {
        out.files = change.into_iter().map(|(path, _)| path).collect();
        return Ok(out);
    }
    // One written while this was worked out is somebody's, and newer: it is not written over.
    let still = track.shoot().ok_or_else(failed)?;
    change.retain(|(path, _)| {
        let stays = still.head == now.head && still.files.get(path) == now.files.get(path);
        if !stays {
            out.merged.retain(|merged| merged != path);
            out.left.push(LeftOut { path: path.clone(), why: "it is being written right now".into() });
        }
        stays
    });
    for (path, why) in reader.put(&change) {
        change.retain(|(changed, _)| *changed != path);
        out.merged.retain(|changed| *changed != path);
        out.left.push(LeftOut { path, why });
    }
    out.files = change.iter().map(|(path, _)| path.clone()).collect();
    // As it was just before, so that this can be taken back as a turn can.
    let after = track.shoot().unwrap_or_else(|| now.clone());
    let wrote: BTreeSet<String> = out.files.iter().cloned().collect();
    let point = Point { at: at.clone(), until: Some(crate::time::now()), said: format!("Back to before: {}", first.said), back: true, begin: now, end: after.clone(), ..Point::default() };
    out.undo = close(&track, &mut data, point, &wrote, &[]);
    drop(data);
    if own {
        // The turn goes on from here.
        begin_at(engine, &track, Open { at: crate::time::now(), said: String::new(), begin: Some(after), touched: true, wrote: BTreeSet::new() });
    }
    Ok(out)
}

/// How its agent is told of what the person took back.
pub(crate) fn words(out: &UndoOut) -> Option<String> {
    let named = out.files.iter().take(6).cloned().collect::<Vec<_>>().join(", ");
    let more = if out.files.len() > 6 { format!(" and {} more", out.files.len() - 6) } else { String::new() };
    (!out.files.is_empty()).then(|| format!("the person undid your changes to {named}{more}. Read them again before you edit them, and do not redo that work unasked."))
}

/// The person took files of `session` back: its chat's agent is told with their next words ([`news`]),
/// and the chat says it now.
pub(crate) fn tell(engine: &Engine, session: Id, out: &UndoOut) {
    if let Some(words) = words(out) {
        lock(&engine.undo.news).insert(session, words);
        let files = match out.files.len() { 1 => "1 file is".to_string(), n => format!("{n} files are") };
        let said = if out.said.is_empty() { String::new() } else { format!(" \u{201c}{}\u{201d}", out.said) };
        crate::chat::note(engine, session, "undone", &format!("{files} as before{said}."));
    }
}

/// What to tell the agent of `session` of its undone work; once.
pub(crate) fn news(engine: &Engine, session: Id) -> Option<String> {
    lock(&engine.undo.news).remove(&session)
}

/// The session closed: its points go.
pub(crate) fn forget(engine: &Engine, session: Id) {
    lock(&engine.undo.news).remove(&session);
    lock(&engine.undo.spans).retain(|span| span.session != session);
    if let Some(track) = lock(&engine.undo.tracks).remove(&session) {
        track.settled(WAITS);
    }
    if let Some(root) = root(engine) {
        let _ = std::fs::remove_dir_all(root.join(session.to_string()));
    }
}

/// As an engine starts: the turns the last one stopped in the middle of end here, before anybody
/// works on, and the points of sessions that closed without it go.
pub fn sweep(engine: &Engine) {
    let Some(root) = root(engine).filter(|root| root.is_dir()) else { return };
    let Ok(open) = engine.read_store("undo", |conn| {
        let mut stmt = conn.prepare("SELECT id, worktree FROM sessions WHERE state != 'closed'").map_err(crate::engine::internal)?;
        let rows = stmt.query_map([], |r| Ok((r.get::<_, Id>(0)?, r.get::<_, String>(1)?))).map_err(crate::engine::internal)?.collect::<rusqlite::Result<HashMap<_, _>>>().map_err(crate::engine::internal)?;
        Ok(rows)
    }) else { return };
    for entry in std::fs::read_dir(root).into_iter().flatten().flatten() {
        let Some(id) = entry.file_name().to_str().and_then(|name| name.parse::<Id>().ok()) else { continue };
        let Some(worktree) = open.get(&id) else {
            let _ = std::fs::remove_dir_all(entry.path());
            continue;
        };
        let cut = std::fs::read(entry.path().join("open")).ok().and_then(|bytes| serde_json::from_slice::<Open>(&bytes).ok());
        if let (Some(cut), Some(track)) = (cut, track(engine, id, Path::new(worktree))) {
            // Whether a tool ran in it is not known: what differs says.
            lock(&track.data).open = Some(Open { touched: true, ..cut });
            end(engine, &track, &crate::time::now());
        }
    }
}

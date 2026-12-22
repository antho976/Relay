//! Each chat's pull request: what GitHub says of the branch a chat works on, shown beside its
//! name in the window (`ChatView::pr`; docs/engine/CHAT.md, "Its pull request").
//!
//! Learned on a thread of its own, never with the store held: one GitHub query a project
//! (`gh api graphql`, every open chat's branch at once, its pull requests and whether the branch
//! is still there), every [`EVERY`] while a project has chats on branches of their own, and
//! [`SOON`] after what changes it: a push, a pull request opened or merged, a fetch, a chat's turn
//! ending ([`nudge`]). What it learned is kept here by session, so `chat::view` reads it with no
//! I/O, and a chat whose state changed is told as `chat.changed`. No `gh`, not signed in, offline
//! or a repository GitHub does not know: no state, nothing said, and that project rests for
//! [`REST`] before it is asked again (a nudge asks at once).
//!
//! A chat whose pull request merged has its folder looked at too: whatever is in it that the pull
//! request does not hold — a change, a file, a commit — is told with its state (`left`,
//! `commits_left`), what never needs saving apart (`crate::leftovers`). With nothing left, the
//! chat is closed once it has rested a while ([`settle`]), and its folder goes with it.

use crate::engine::Engine;
use relay_bus::ops::chat::ChatPr;
use relay_bus::types::Id;
use serde_json::Value;
use std::collections::{HashMap, HashSet};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::{Arc, Condvar, Mutex, MutexGuard, Weak};
use std::time::{Duration, Instant};

/// How often a project with chats on branches of their own is asked: a pull request merged or
/// closed on GitHub's own page is seen within this.
const EVERY: Duration = Duration::from_secs(3 * 60);
/// The first look after the engine starts, once it has settled.
const FIRST: Duration = Duration::from_secs(20);
/// How long a nudge waits, so a push and the pull request opened after it are one look.
const SOON: Duration = Duration::from_secs(8);
/// The least time between two looks at one project, however often it is nudged.
const GAP: Duration = Duration::from_secs(20);
/// A project GitHub could not be asked about rests this long.
const REST: Duration = Duration::from_secs(15 * 60);
/// How long a merged chat with nothing left rests before it is closed: the person may still be
/// reading it, or about to write in it.
const QUIET: Duration = Duration::from_secs(5 * 60);
/// The most paths of what is left that a chat's state names.
const LEFT_NAMED: usize = 100;
/// How long one query may take.
const GH_TIMEOUT: Duration = Duration::from_secs(15);
/// The most branches one query names.
const PER_QUERY: usize = 40;
/// The pull requests one query reads of a branch, newest first.
const PRS_PER_BRANCH: usize = 10;

/// What is known, and when each project is next looked at. Its own lock; never the store's.
#[derive(Default)]
pub struct Prs {
    inner: Mutex<Inner>,
    wake: Arc<Wake>,
    /// What answers in GitHub's place, on a stage ([`stand_in`]).
    stand_in: Mutex<Option<Arc<StandIn>>>,
}

type StandIn = dyn Fn(&Path, &[String]) -> Result<HashMap<String, Found>, String> + Send + Sync;

#[derive(Default)]
struct Inner {
    /// What each open chat's branch came to, by its session's id, with the chat's project.
    known: HashMap<Id, (Id, ChatPr)>,
    /// When each project was last looked at.
    looked: HashMap<Id, Instant>,
    /// Projects GitHub could not be asked about, until when they rest.
    resting: HashMap<Id, Instant>,
    /// Projects to look at from this moment, before their turn.
    nudged: HashMap<Id, Instant>,
    /// [`QUIET`], unless a test says otherwise ([`settle_after`]).
    quiet: Option<Duration>,
}

/// Wakes the worker when a project is nudged. Shared with it, so it holds no engine while it waits.
#[derive(Default)]
struct Wake {
    nudged: Mutex<bool>,
    bell: Condvar,
}

fn lock<T>(m: &Mutex<T>) -> MutexGuard<'_, T> {
    m.lock().unwrap_or_else(|p| p.into_inner())
}

/// What GitHub last said of the session's branch.
pub fn of(engine: &Engine, session_id: Id) -> Option<ChatPr> {
    lock(&engine.prs.inner).known.get(&session_id).map(|(_, pr)| pr.clone())
}

/// Something that changes what GitHub says of a project's branches happened: look again soon.
pub fn nudge(engine: &Engine, project_id: Id) {
    lock(&engine.prs.inner).nudged.insert(project_id, Instant::now() + SOON);
    *lock(&engine.prs.wake.nudged) = true;
    engine.prs.wake.bell.notify_one();
}

/// From now on `answer` speaks for GitHub, to the worker as to [`look`]: for a stage, whose
/// repositories GitHub has never seen.
pub fn stand_in(engine: &Engine, answer: impl Fn(&Path, &[String]) -> Result<HashMap<String, Found>, String> + Send + Sync + 'static) {
    *lock(&engine.prs.stand_in) = Some(Arc::new(answer));
}

/// From now on a merged chat with nothing left is closed after `quiet` at rest, not [`QUIET`].
pub fn settle_after(engine: &Engine, quiet: Duration) {
    lock(&engine.prs.inner).quiet = Some(quiet);
}

/// A pull request of a branch, as GitHub has it.
#[derive(Debug, Clone, PartialEq)]
pub struct Pr {
    pub number: u64,
    /// `OPEN`, `CLOSED` or `MERGED`.
    pub state: String,
    /// GitHub cannot merge it as it stands.
    pub conflicting: bool,
    pub draft: bool,
    pub url: String,
    pub title: String,
    /// The commit its head was at.
    pub head: String,
    /// When it merged; empty when it has not.
    pub merged_at: String,
}

/// What GitHub says of one branch: its pull requests from the repository itself, newest first,
/// and whether the branch is on GitHub now.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Found {
    pub prs: Vec<Pr>,
    pub on_github: bool,
    /// The commit it is at there.
    pub tip: Option<String>,
}

/// How a project's branches are asked about: by branch name, what GitHub says of each.
pub type Ask<'a> = &'a dyn Fn(&Path, &[String]) -> Result<HashMap<String, Found>, String>;

/// What a branch's pull requests come to: the newest open one, else the newest. A branch gone
/// from GitHub that was pushed (or had a pull request) and has none merged reads `deleted`, the
/// work on GitHub gone; nothing pushed and no pull request is no state at all.
pub fn judge(found: &Found, pushed: bool) -> Option<ChatPr> {
    let pr = chosen(found);
    let gone = !found.on_github && (pushed || pr.is_some());
    let state = match pr {
        Some(pr) if pr.state == "OPEN" => if pr.conflicting { "conflicts" } else { "open" },
        Some(pr) if pr.state == "MERGED" => "merged",
        Some(_) if gone => "deleted",
        Some(_) => "closed",
        None if gone => "deleted",
        None => return None,
    };
    Some(ChatPr {
        state: state.into(),
        number: pr.map(|pr| pr.number),
        url: pr.map(|pr| pr.url.clone()),
        title: pr.map(|pr| pr.title.clone()),
        draft: pr.is_some_and(|pr| pr.state == "OPEN" && pr.draft),
        left: Vec::new(),
        commits_left: 0,
    })
}

/// The pull request a branch reads as: its newest open one, else its newest.
fn chosen(found: &Found) -> Option<&Pr> {
    found.prs.iter().find(|pr| pr.state == "OPEN").or(found.prs.first())
}

/// An open chat on a branch of its own, as the store has it.
#[derive(Debug, Clone)]
struct Chat {
    id: Id,
    project_id: Id,
    name: String,
    branch: String,
    worktree: String,
    /// The project's shared branch.
    base: String,
}

/// Every open chat on a branch that is not its project's base, with its project's folder.
fn chats(engine: &Engine) -> Vec<(Chat, PathBuf)> {
    engine.read_store("chat_pr", |conn| {
        let mut statement = conn.prepare_cached(
            "SELECT s.id, s.project_id, s.name, s.branch, s.worktree, p.path, p.base_branch FROM sessions s JOIN projects p ON p.id = s.project_id
             WHERE s.provider = 'claude' AND s.state != 'closed' AND s.branch != '' AND s.branch != p.base_branch ORDER BY s.id",
        ).map_err(crate::engine::internal)?;
        let rows = statement.query_map([], |row| Ok((
            Chat { id: row.get(0)?, project_id: row.get(1)?, name: row.get(2)?, branch: row.get(3)?, worktree: row.get(4)?, base: row.get(6)? },
            PathBuf::from(row.get::<_, String>(5)?),
        )))
            .map_err(crate::engine::internal)?;
        rows.collect::<Result<_, _>>().map_err(crate::engine::internal)
    }).unwrap_or_default()
}

/// The repository's branches and their pushes, from one `git for-each-ref`: each local branch's
/// tip, and whether a branch of that name was ever pushed (a remote has it, or it tracks its own
/// name on one).
#[derive(Debug, Default)]
struct Refs {
    tips: HashMap<String, String>,
    pushed: HashSet<String>,
}

fn refs(repo: &Path) -> Option<Refs> {
    let mut command = Command::new("git");
    command.arg("-C").arg(repo).args(["for-each-ref", "--format=%(refname)%00%(objectname)%00%(upstream)", "refs/heads", "refs/remotes"])
        .env("GIT_OPTIONAL_LOCKS", "0");
    let out = crate::proc::output_with_timeout(&mut command, Duration::from_secs(10)).ok()??;
    out.status.success().then(|| read_refs(&String::from_utf8_lossy(&out.stdout)))
}

fn read_refs(listed: &str) -> Refs {
    let mut found = Refs::default();
    let mut remote = Vec::new();
    for line in listed.lines() {
        let mut parts = line.split('\0');
        let (Some(name), Some(sha), upstream) = (parts.next(), parts.next(), parts.next().unwrap_or("")) else { continue };
        if let Some(branch) = name.strip_prefix("refs/heads/") {
            found.tips.insert(branch.to_string(), sha.to_string());
            if upstream.strip_prefix("refs/remotes/").and_then(|on| on.split_once('/')).is_some_and(|(_, theirs)| theirs == branch) {
                found.pushed.insert(branch.to_string());
            }
        } else if let Some(on) = name.strip_prefix("refs/remotes/") {
            remote.push(on.to_string());
        }
    }
    // `origin/relay/calm-otter` is `relay/calm-otter` pushed; a remote's own name may hold no slash.
    let branches: Vec<String> = found.tips.keys().cloned().collect();
    for branch in branches {
        if remote.iter().any(|on| on.split_once('/').is_some_and(|(_, theirs)| theirs == branch)) {
            found.pushed.insert(branch);
        }
    }
    found
}

/// Looks at one project now: its open chats' branches asked of GitHub through `ask`, what each
/// comes to kept, and every chat whose state changed told. The store is read once, briefly.
pub fn look(engine: &Engine, project_id: Id, ask: Ask) {
    let open: Vec<(Chat, PathBuf)> = chats(engine).into_iter().filter(|(chat, _)| chat.project_id == project_id).collect();
    lock(&engine.prs.inner).looked.insert(project_id, Instant::now());
    let Some((repo, base)) = open.first().map(|(chat, repo)| (repo.clone(), chat.base.clone())) else {
        forget(engine, project_id, &HashSet::new());
        return;
    };
    let Some(refs) = refs(&repo) else { return };
    let mut branches: Vec<String> = open.iter().map(|(chat, _)| chat.branch.clone()).filter(|branch| refs.tips.contains_key(branch)).collect();
    branches.sort();
    branches.dedup();
    if branches.is_empty() {
        forget(engine, project_id, &HashSet::new());
        return;
    }
    // The shared branch too: whether it moved there (`behind`).
    branches.push(base.clone());
    let found = match ask(&repo, &branches) {
        Ok(found) => found,
        Err(why) => {
            // It may have moved from this PC all the same: a fetch or a push by one of its sessions.
            crate::behind::base_moved(engine, project_id, &repo, &base);
            // What was known stands: offline for a while is no reason to take the marks away.
            tracing::debug!(project_id, %why, "GitHub could not be asked about the chats' branches");
            lock(&engine.prs.inner).resting.insert(project_id, Instant::now() + REST);
            return;
        }
    };
    lock(&engine.prs.inner).resting.remove(&project_id);
    if let Some(tip) = found.get(&base).and_then(|found| found.tip.as_deref()) {
        let here = gix::open(&repo).is_ok_and(|repo| gix::ObjectId::from_hex(tip.as_bytes()).is_ok_and(|tip| repo.has_object(tip)));
        if !here {
            if let Err(error) = crate::handlers::git::fetch_remote(&repo) {
                tracing::debug!(project_id, error = %error.message, "the shared branch moved and could not be fetched");
            }
        }
    }
    crate::behind::base_moved(engine, project_id, &repo, &base);
    // What each comes to, and of one merged, what its folder holds that the pull request does
    // not: git in each such folder, with nothing locked.
    let mut settled = Vec::new();
    let judged: Vec<(&Chat, Option<ChatPr>)> = open.iter().map(|(chat, _)| {
        let found = found.get(&chat.branch);
        let mut now = found.and_then(|found| judge(found, refs.pushed.contains(&chat.branch)));
        let merged = found.and_then(chosen).filter(|pr| pr.state == "MERGED");
        if let (Some(pr), Some(merged)) = (now.as_mut(), merged) {
            if let Some((files, commits)) = left(&repo, chat, &merged.head) {
                if files.is_empty() && commits == 0 {
                    settled.push((chat, merged));
                }
                pr.left = files.into_iter().take(LEFT_NAMED).collect();
                pr.commits_left = commits;
            }
        }
        (chat, now)
    }).collect();
    let mut changed = Vec::new();
    let mut kept = HashSet::new();
    {
        let mut inner = lock(&engine.prs.inner);
        for (chat, now) in judged {
            let before = inner.known.get(&chat.id).map(|(_, pr)| pr);
            if before != now.as_ref() {
                changed.push(chat.id);
            }
            match now {
                Some(pr) => {
                    kept.insert(chat.id);
                    inner.known.insert(chat.id, (project_id, pr));
                }
                None => {
                    inner.known.remove(&chat.id);
                }
            }
        }
    }
    forget(engine, project_id, &kept);
    for id in changed {
        crate::chat::emit_changed(engine, id);
    }
    for (chat, merged) in settled {
        settle(engine, chat, merged);
    }
}

/// What the pooled folder of a chat whose pull request merged at `head` holds that the pull
/// request does not: the paths of what removing it would lose, what never needs saving apart
/// (`session::left_in`), and how many commits it is on past `head`. None for a folder Relay never
/// removes (not one of its own), or one that could not be looked at.
fn left(repo: &Path, chat: &Chat, head: &str) -> Option<(Vec<String>, u32)> {
    let wt = Path::new(&chat.worktree);
    if !wt.starts_with(crate::worktree::pool_dir(repo)) || !wt.join(".git").exists() {
        return None;
    }
    let commits = commits_past(wt, head)?;
    Some((crate::handlers::session::left_in(wt)?, commits))
}

/// How many commits the checkout at `wt` is on that the commit `head` does not hold. None when
/// that cannot be told: `head` is not in the repository (pushed from elsewhere, never fetched).
fn commits_past(wt: &Path, head: &str) -> Option<u32> {
    if head.len() < 7 || !head.bytes().all(|b| b.is_ascii_hexdigit()) {
        return None;
    }
    let mut command = Command::new("git");
    command.arg("-C").arg(wt).args(["rev-list", "--count", &format!("{head}..HEAD")]).env("GIT_OPTIONAL_LOCKS", "0");
    let out = crate::proc::output_with_timeout(&mut command, Duration::from_secs(10)).ok()??;
    if !out.status.success() {
        return None;
    }
    String::from_utf8_lossy(&out.stdout).trim().parse().ok()
}

/// Closes a chat whose pull request merged and whose folder holds nothing it lacks, the folder
/// with it (`session.close`, sparing only what never needs saving: `crate::leftovers`). Only once
/// the chat has rested [`QUIET`] — no turn under way, nothing waiting for the person — when it
/// started before the merge (its work is what merged), and while nobody but its agent, and its
/// terminal's shell at a prompt, works in the folder. `session.close` looks at the folder again,
/// before it stops the agent and after, and refuses for anything not on the list.
fn settle(engine: &Engine, chat: &Chat, merged: &Pr) {
    let Some(view) = crate::chat::as_now(engine, chat.id) else { return };
    let quiet = lock(&engine.prs.inner).quiet.unwrap_or(QUIET);
    let at = |stamp: &str| stamp.parse::<jiff::Timestamp>().ok();
    let (Some(last), Some(started), Some(merged_at)) = (at(&view.updated_at), at(&view.started_at), at(&merged.merged_at)) else { return };
    let rested = jiff::Timestamp::now().as_millisecond() - last.as_millisecond() >= quiet.as_millis() as i64;
    if !matches!(view.state.as_str(), "idle" | "asleep") || view.asks > 0 || !rested || started >= merged_at {
        return;
    }
    let agent: Vec<u32> = crate::chat::pid(engine, chat.id).into_iter().collect();
    let shells: Vec<u32> = engine.read_store("chat_pr.settle", |conn| {
        let mut statement = conn.prepare_cached("SELECT id FROM sessions WHERE beside = ?1 AND state != 'closed'").map_err(crate::engine::internal)?;
        let ids = statement.query_map([&chat.name], |row| row.get::<_, Id>(0)).map_err(crate::engine::internal)?;
        ids.collect::<Result<Vec<_>, _>>().map_err(crate::engine::internal)
    }).unwrap_or_default().into_iter().filter_map(|id| engine.pty(id).map(|pty| pty.pid())).collect();
    if crate::disk_sweep::someone_else_inside(Path::new(&chat.worktree), &agent, &shells) {
        tracing::debug!(session = %chat.name, "merged, and someone works in its folder: kept for now");
        return;
    }
    let close = relay_bus::Request::new(relay_bus::Actor::User, "session.close", serde_json::json!({"session": chat.name, "discard_leftovers": true}));
    match engine.dispatch(close, crate::engine::Door::InProcess).into_result() {
        Ok(_) => tracing::info!(session = %chat.name, pr = merged.number, "its pull request merged and its folder held nothing more: closed, the folder removed"),
        Err(error) => tracing::debug!(session = %chat.name, pr = merged.number, %error, "its pull request merged; closing it was refused, so its folder is kept"),
    }
}

/// Drops what is known of the project's chats other than `kept`: closed, or with no state now.
fn forget(engine: &Engine, project_id: Id, kept: &HashSet<Id>) {
    let gone: Vec<Id> = {
        let mut inner = lock(&engine.prs.inner);
        let gone: Vec<Id> = inner.known.iter().filter(|(id, (project, _))| *project == project_id && !kept.contains(id)).map(|(id, _)| *id).collect();
        for id in &gone {
            inner.known.remove(id);
        }
        gone
    };
    for id in gone {
        crate::chat::emit_changed(engine, id);
    }
}

/// Asks GitHub about `branches` of the repository at `repo`: one `gh api graphql` for each
/// [`PER_QUERY`] of them, their names passed as variables, never written into the query.
pub fn ask_github(repo: &Path, branches: &[String]) -> Result<HashMap<String, Found>, String> {
    let gh = crate::branch_cleanup::gh().ok_or("gh is not installed")?;
    let mut found = HashMap::new();
    for chunk in branches.chunks(PER_QUERY) {
        let mut command = Command::new(&gh);
        command.current_dir(repo).env("GH_PROMPT_DISABLED", "1")
            // `-F` fills `{owner}` and `{repo}` from the repository's own remote.
            .args(["api", "graphql", "-F", "owner={owner}", "-F", "name={repo}"]);
        let mut wanted = String::from("$owner: String!, $name: String!");
        let mut asked = String::new();
        for (at, branch) in chunk.iter().enumerate() {
            wanted.push_str(&format!(", $b{at}: String!, $r{at}: String!"));
            asked.push_str(&format!(
                " p{at}: pullRequests(headRefName: $b{at}, first: {PRS_PER_BRANCH}, orderBy: {{field: CREATED_AT, direction: DESC}}) \
                 {{ nodes {{ number state mergeable isDraft url title headRefOid mergedAt isCrossRepository }} }} r{at}: ref(qualifiedName: $r{at}) {{ target {{ oid }} }}"
            ));
            // `-f` is a string as it is: no `@file`, no number or boolean made of it.
            command.arg("-f").arg(format!("b{at}={branch}")).arg("-f").arg(format!("r{at}=refs/heads/{branch}"));
        }
        command.arg("-f").arg(format!("query=query({wanted}) {{ repository(owner: $owner, name: $name) {{{asked} }} }}"));
        let out = crate::proc::output_with_timeout(&mut command, GH_TIMEOUT)
            .map_err(|error| error.to_string())?
            .ok_or_else(|| format!("gh did not answer within {}s", GH_TIMEOUT.as_secs()))?;
        if !out.status.success() {
            return Err(String::from_utf8_lossy(&out.stderr).trim().to_string());
        }
        let answer: Value = serde_json::from_slice(&out.stdout).map_err(|error| error.to_string())?;
        found.extend(read_answer(&answer, chunk)?);
    }
    Ok(found)
}

/// The branches of one query, from its answer.
fn read_answer(answer: &Value, branches: &[String]) -> Result<HashMap<String, Found>, String> {
    let repository = &answer["data"]["repository"];
    if !repository.is_object() {
        return Err(answer["errors"][0]["message"].as_str().unwrap_or("GitHub knows no such repository").to_string());
    }
    let text = |value: &Value| value.as_str().unwrap_or_default().to_string();
    Ok(branches.iter().enumerate().map(|(at, branch)| {
        let prs = repository[format!("p{at}")]["nodes"].as_array().into_iter().flatten()
            // A fork's branch of the same name is someone else's.
            .filter(|pr| pr["isCrossRepository"] != true)
            .filter_map(|pr| Some(Pr {
                number: pr["number"].as_u64()?, state: text(&pr["state"]), conflicting: pr["mergeable"] == "CONFLICTING",
                draft: pr["isDraft"] == true, url: text(&pr["url"]), title: text(&pr["title"]), head: text(&pr["headRefOid"]),
                merged_at: text(&pr["mergedAt"]),
            }))
            .collect();
        let on = &repository[format!("r{at}")];
        (branch.clone(), Found { prs, on_github: !on.is_null(), tip: on["target"]["oid"].as_str().map(str::to_string) })
    }).collect())
}

/// When the project is next due a look: nudged, after the gap since its last; else a turn of
/// [`EVERY`], unless it rests.
fn due(inner: &Inner, project_id: Id, started: Instant) -> Instant {
    let looked = inner.looked.get(&project_id).copied();
    if let Some(nudged) = inner.nudged.get(&project_id) {
        return looked.map_or(*nudged, |looked| (*nudged).max(looked + GAP));
    }
    let turn = looked.map_or(started + FIRST, |looked| looked + EVERY);
    inner.resting.get(&project_id).map_or(turn, |rest| turn.max(*rest))
}

/// One round of the worker: every project whose look is due, looked at. How long until the next.
fn round(engine: &Engine, started: Instant, ask: Ask) -> Duration {
    let mut projects: Vec<Id> = chats(engine).into_iter().map(|(chat, _)| chat.project_id).collect();
    projects.sort_unstable();
    projects.dedup();
    let open: HashSet<Id> = projects.iter().copied().collect();
    let now = Instant::now();
    let ready: Vec<Id> = {
        let mut inner = lock(&engine.prs.inner);
        // A project with no chat on a branch of its own any more: what was known of it goes.
        let left: Vec<Id> = inner.known.values().map(|(project, _)| *project).filter(|project| !open.contains(project)).collect();
        drop(inner);
        for project in left {
            forget(engine, project, &HashSet::new());
        }
        inner = lock(&engine.prs.inner);
        inner.nudged.retain(|project, _| open.contains(project));
        let ready: Vec<Id> = projects.iter().copied().filter(|project| due(&inner, *project, started) <= now).collect();
        for project in &ready {
            inner.nudged.remove(project);
        }
        ready
    };
    for project in ready {
        if engine.is_quitting() {
            break;
        }
        look(engine, project, ask);
    }
    let inner = lock(&engine.prs.inner);
    let next = projects.iter().map(|project| due(&inner, *project, started)).min().unwrap_or(now + EVERY);
    next.saturating_duration_since(Instant::now()).max(Duration::from_secs(1))
}

/// The worker. Holds only a weak reference between rounds, so it never keeps an engine alive.
pub fn spawn(engine: &Arc<Engine>) {
    let weak: Weak<Engine> = Arc::downgrade(engine);
    let wake = engine.prs.wake.clone();
    let started = Instant::now();
    std::thread::Builder::new().name("chat-prs".into()).spawn(move || {
        crate::background_priority();
        let mut wait = FIRST;
        loop {
            {
                let nudged = lock(&wake.nudged);
                let (mut nudged, _) = wake.bell.wait_timeout_while(nudged, wait, |nudged| !*nudged).unwrap_or_else(|p| p.into_inner());
                *nudged = false;
            }
            let Some(engine) = weak.upgrade().filter(|engine| !engine.is_quitting()) else { return };
            let stand_in = lock(&engine.prs.stand_in).clone();
            wait = match stand_in {
                Some(answer) => round(&engine, started, &*answer),
                None => round(&engine, started, &ask_github),
            };
        }
    }).ok();
}

#[cfg(test)]
mod tests {
    use super::*;

    fn pr(number: u64, state: &str) -> Pr {
        Pr { number, state: state.into(), conflicting: false, draft: false, url: format!("https://github.com/o/r/pull/{number}"), title: "Fix the list".into(), head: "a".repeat(40), merged_at: String::new() }
    }

    fn state(found: &Found, pushed: bool) -> Option<String> {
        judge(found, pushed).map(|pr| pr.state)
    }

    #[test]
    fn a_branch_reads_as_its_newest_open_pull_request_else_its_newest() {
        let found = |prs: Vec<Pr>| Found { prs, on_github: true, tip: None };
        assert_eq!(state(&found(vec![pr(9, "CLOSED"), pr(7, "OPEN")]), true).as_deref(), Some("open"));
        assert_eq!(judge(&found(vec![pr(9, "CLOSED"), pr(7, "OPEN")]), true).unwrap().number, Some(7));
        assert_eq!(state(&found(vec![pr(9, "MERGED"), pr(7, "CLOSED")]), true).as_deref(), Some("merged"));
        assert_eq!(state(&found(vec![pr(9, "CLOSED"), pr(7, "MERGED")]), true).as_deref(), Some("closed"));
        let mut conflicting = pr(4, "OPEN");
        conflicting.conflicting = true;
        assert_eq!(state(&found(vec![conflicting]), true).as_deref(), Some("conflicts"));
        let mut draft = pr(5, "OPEN");
        draft.draft = true;
        assert!(judge(&found(vec![draft]), true).unwrap().draft);
        // Pushed and no pull request yet: nothing to show.
        assert_eq!(state(&found(Vec::new()), true), None);
    }

    #[test]
    fn a_branch_gone_from_github_reads_deleted_unless_its_work_merged() {
        let gone = |prs: Vec<Pr>| Found { prs, on_github: false, tip: None };
        assert_eq!(state(&gone(Vec::new()), true).as_deref(), Some("deleted"));
        assert_eq!(state(&gone(vec![pr(3, "CLOSED")]), false).as_deref(), Some("deleted"));
        // GitHub deletes a merged branch by itself: that is no loss.
        assert_eq!(state(&gone(vec![pr(3, "MERGED")]), true).as_deref(), Some("merged"));
        // Never pushed: not on GitHub because it never was.
        assert_eq!(state(&gone(Vec::new()), false), None);
    }

    #[test]
    fn a_branch_counts_as_pushed_by_a_remote_of_its_name_or_its_own_upstream() {
        let listed = [
            "refs/heads/main\0aaa\0refs/remotes/origin/main",
            "refs/heads/relay/calm-otter\0bbb\0",
            "refs/heads/relay/brisk-hare\0ccc\0refs/remotes/origin/relay/brisk-hare",
            // Started from the base, it tracks the base: not a push of its own.
            "refs/heads/relay/amber-fox\0ddd\0refs/remotes/origin/main",
            "refs/remotes/origin/main\0aaa\0",
            "refs/remotes/upstream/relay/calm-otter\0bbb\0",
        ].join("\n");
        let refs = read_refs(&listed);
        assert_eq!(refs.tips.get("relay/calm-otter").map(String::as_str), Some("bbb"));
        let mut pushed: Vec<&str> = refs.pushed.iter().map(String::as_str).collect();
        pushed.sort();
        assert_eq!(pushed, ["main", "relay/brisk-hare", "relay/calm-otter"]);
    }

    #[test]
    fn an_answer_is_read_by_branch_and_a_forks_pull_requests_are_left_out() {
        let answer = serde_json::json!({"data": {"repository": {
            "p0": {"nodes": [
                {"number": 12, "state": "OPEN", "mergeable": "CONFLICTING", "isDraft": false, "url": "u", "title": "t", "headRefOid": "h", "isCrossRepository": true},
                {"number": 11, "state": "MERGED", "mergeable": "UNKNOWN", "isDraft": false, "url": "u", "title": "t", "headRefOid": "h", "isCrossRepository": false},
            ]},
            "r0": null,
            "p1": {"nodes": []},
            "r1": {"target": {"oid": "abc"}},
        }}});
        let found = read_answer(&answer, &["relay/a".into(), "relay/b".into()]).unwrap();
        assert_eq!(found["relay/a"].prs.iter().map(|pr| pr.number).collect::<Vec<_>>(), [11]);
        assert!(!found["relay/a"].on_github && found["relay/b"].on_github && found["relay/b"].prs.is_empty());
        assert_eq!((found["relay/a"].tip.as_deref(), found["relay/b"].tip.as_deref()), (None, Some("abc")));
        let refused = serde_json::json!({"data": {"repository": null}, "errors": [{"message": "Could not resolve to a Repository"}]});
        assert_eq!(read_answer(&refused, &["relay/a".into()]).unwrap_err(), "Could not resolve to a Repository");
    }

    #[test]
    fn a_nudge_comes_soon_but_never_sooner_than_the_gap_and_a_rest_holds_only_the_clock() {
        let started = Instant::now();
        let mut inner = Inner::default();
        assert_eq!(due(&inner, 1, started), started + FIRST);
        let looked = Instant::now();
        inner.looked.insert(1, looked);
        assert_eq!(due(&inner, 1, started), looked + EVERY);
        inner.resting.insert(1, looked + REST);
        assert_eq!(due(&inner, 1, started), looked + REST);
        inner.nudged.insert(1, looked + Duration::from_secs(1));
        assert_eq!(due(&inner, 1, started), looked + GAP, "a nudge waits out the gap since the last look");
        inner.nudged.insert(1, looked + Duration::from_secs(60));
        assert_eq!(due(&inner, 1, started), looked + Duration::from_secs(60), "and asks through a rest");
    }
}

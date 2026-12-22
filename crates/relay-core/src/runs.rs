//! Background runs: a command that outlives the shell that started it (BUS.md §10.22).
//!
//! An agent's shell is Claude Code's, and Claude Code ends a background command after its own
//! limit: a 30-minute film was killed halfway. `relay turn --background --expect 30m -- command`
//! opens a run here (`machine.run.open`), which says where its output goes, and starts
//! `relay turn --run <id> …` in a session of its own, out of Claude Code's reach. That process
//! takes its turn on the machine as any `relay turn` does (`machine.claim` with `run_id`), runs the
//! command with its output going to the run's file, and says how it ended (`machine.ended`). Relay
//! keeps the record, shows the run in `machine.turns` with its expected time, and tells the session
//! when it ends: priority mail with its exit code, how long it ran, where its output is and its last
//! lines, which wakes an agent asleep at its prompt (`machine.run.ended` is emitted too).
//!
//! What a run survives, and what it does not:
//! - Its chat parked, or its agent ended: it goes on, and the end is told when the chat is next
//!   written to (mail waits for it). The person gets a notification when nobody runs to read it.
//! - Its session closed: it is stopped; nobody is left to tell.
//! - Stop pressed in its chat: the agent's turn stops, the run goes on and the chat says so; it is
//!   stopped with `machine.run.stop` (by the agent when asked, or by the person on the bus).
//! - Relay restarting: its process is not Relay's child and goes on. Relay reads the records back
//!   ([`restore`]): one still running takes its turn again and is told as usual when it ends (its
//!   process keeps trying to say so while Relay is away); one whose process is gone is told to its
//!   session as lost, with where its output is. Nothing is lost silently.
//!
//! Each run is a folder `runs/<id>` beside the store, with `run.json` and `output.log`, kept for a
//! week after it ends. Nothing here polls: a run's end is said by its own process.

use crate::engine::{Engine, IntoBus};
use relay_bus::error::BusError;
use relay_bus::ops::machine::Run as View;
use relay_bus::types::Id;
use serde::{Deserialize, Serialize};
use serde_json::json;
use std::collections::BTreeMap;
use std::io::{Read, Seek, SeekFrom};
use std::path::PathBuf;
use std::sync::{Arc, Condvar, Mutex, MutexGuard};
use std::time::{Duration, Instant};

/// The event a run's end emits, with the run.
pub const ENDED: &str = "machine.run.ended";
/// How long an ended run's record and output are kept.
const KEPT_DAYS: i64 = 7;
/// How long a stopped run has to end before it is made to.
const STOP_GRACE: Duration = Duration::from_secs(10);
/// The longest `machine.run.get` waits, below Claude Code's longest command (10 minutes).
pub const WAIT_MAX_S: u32 = 540;
/// The most lines of output an answer carries.
const LINES_MAX: u32 = 200;
/// The lines of output its session is told with its end.
const TOLD_LINES: usize = 5;

#[derive(Clone, Debug, Default, Serialize, Deserialize)]
struct Run {
    id: Id,
    session_id: Option<Id>,
    session: Option<String>,
    what: String,
    command: String,
    cwd: Option<String>,
    expect_minutes: Option<u32>,
    asked_at: String,
    started_at: Option<String>,
    ended_at: Option<String>,
    /// The process that carries it out (`relay turn --run`), and when it started in clock ticks,
    /// so a reused number is not taken for it.
    pid: Option<u32>,
    pid_started: Option<u64>,
    code: Option<i32>,
    signal: Option<i32>,
    outcome: Option<String>,
    /// Who asked it to stop, as its outcome says it.
    stopping: Option<String>,
    /// What its turn asked for, to take it again after a restart.
    ask: RunAsk,
}

/// A run's turn as it asked for it.
#[derive(Clone, Debug, Default, Serialize, Deserialize)]
struct RunAsk {
    memory_mb: f64,
    gpu_mb: f64,
    kind: Option<String>,
    at_once: Option<u32>,
    alone: bool,
}

#[derive(Default)]
struct State {
    runs: BTreeMap<Id, Run>,
    /// The folder the records are in, once read.
    dir: Option<PathBuf>,
}

/// The background runs of one engine. Its own lock, never the store's.
#[derive(Default)]
pub struct Runs {
    state: Mutex<State>,
    /// Signalled when a run ends, for `machine.run.get`'s wait.
    ended: Condvar,
}

/// The runs, read from disk the first time.
fn state(engine: &Engine) -> MutexGuard<'_, State> {
    let mut state = engine.runs.state.lock().unwrap_or_else(|poison| poison.into_inner());
    if state.dir.is_none() {
        let dir = folder(engine);
        state.runs = read(&dir);
        state.dir = Some(dir);
    }
    state
}

/// `runs/` beside the store; a folder of its own for an engine whose store is in memory.
fn folder(engine: &Engine) -> PathBuf {
    let store = engine.store.path();
    if store == std::path::Path::new(":memory:") {
        std::env::temp_dir().join(format!("relay-runs-{}-{}", std::process::id(), uuid::Uuid::new_v4().simple()))
    } else {
        store.with_file_name("runs")
    }
}

/// The records in `dir`; those ended more than [`KEPT_DAYS`] ago are removed with their output.
fn read(dir: &std::path::Path) -> BTreeMap<Id, Run> {
    let cutoff = crate::time::days_ago(KEPT_DAYS);
    let mut runs = BTreeMap::new();
    for entry in std::fs::read_dir(dir).into_iter().flatten().flatten() {
        let Some(run) = std::fs::read(entry.path().join("run.json")).ok().and_then(|bytes| serde_json::from_slice::<Run>(&bytes).ok()) else { continue };
        if run.ended_at.as_deref().is_some_and(|at| at < cutoff.as_str()) {
            let _ = std::fs::remove_dir_all(entry.path());
        } else {
            runs.insert(run.id, run);
        }
    }
    runs
}

fn run_dir(state: &State, id: Id) -> PathBuf {
    state.dir.clone().unwrap_or_default().join(id.to_string())
}

/// Write a run's record. Small, but never with the store held.
fn save(engine: &Engine, id: Id) {
    let (dir, run) = {
        let state = state(engine);
        let Some(run) = state.runs.get(&id) else { return };
        (run_dir(&state, id), run.clone())
    };
    let written = std::fs::create_dir_all(&dir).and_then(|()| {
        let bytes = serde_json::to_vec_pretty(&run).map_err(std::io::Error::other)?;
        let part = dir.join("run.json.part");
        std::fs::write(&part, bytes)?;
        std::fs::rename(&part, dir.join("run.json"))
    });
    if let Err(error) = written {
        tracing::warn!(run = id, %error, "could not keep a background run's record");
    }
}

/// Seconds from `from` to `to` (now, when `None`).
fn seconds(from: &str, to: Option<&str>) -> Option<u64> {
    let from: jiff::Timestamp = from.parse().ok()?;
    let to: jiff::Timestamp = match to { Some(to) => to.parse().ok()?, None => jiff::Timestamp::now() };
    u64::try_from(to.as_second() - from.as_second()).ok()
}

/// The last `lines` lines of a run's output.
fn tail(path: &std::path::Path, lines: usize) -> Vec<String> {
    if lines == 0 {
        return Vec::new();
    }
    let Ok(mut file) = std::fs::File::open(path) else { return Vec::new() };
    let size = file.metadata().map(|meta| meta.len()).unwrap_or(0);
    let from = size.saturating_sub(64 * 1024);
    let mut bytes = Vec::new();
    if file.seek(SeekFrom::Start(from)).and_then(|_| file.read_to_end(&mut bytes)).is_err() {
        return Vec::new();
    }
    let text = String::from_utf8_lossy(&bytes);
    let all: Vec<&str> = text.lines().skip(usize::from(from > 0)).filter(|line| !line.trim().is_empty()).collect();
    all[all.len().saturating_sub(lines)..].iter().map(|line| {
        // A progress bar redraws itself with returns: its last state is what it says.
        let line = line.rsplit('\r').find(|part| !part.trim().is_empty()).unwrap_or(line);
        relay_chat::cut(line.trim_end(), 500).0
    }).collect()
}

fn view(engine: &Engine, state: &State, run: &Run, lines: usize) -> View {
    let output = run_dir(state, run.id).join("output.log");
    let turn = engine.turns.of_run(run.id);
    let state_name = if run.ended_at.is_some() { "ended" } else if run.started_at.is_some() { "running" } else if run.pid.is_some() { "waiting" } else { "starting" };
    View {
        run_id: run.id, session: run.session.clone(), what: run.what.clone(), command: run.command.clone(), cwd: run.cwd.clone(),
        state: state_name.into(), expect_minutes: run.expect_minutes, asked_at: run.asked_at.clone(),
        started_at: run.started_at.clone(), ended_at: run.ended_at.clone(),
        ran_s: run.started_at.as_deref().and_then(|from| seconds(from, run.ended_at.as_deref())),
        why: turn.and_then(|turn| turn.why).filter(|why| crate::turns::on_hold(why)),
        code: run.code, signal: run.signal, outcome: run.outcome.clone(),
        tail: tail(&output, lines), output: output.display().to_string(),
    }
}

/// A run, as `machine.run.get` answers, with its last `lines` lines.
pub fn get(engine: &Engine, id: Id, lines: u32) -> Result<View, BusError> {
    let state = state(engine);
    let run = state.runs.get(&id).ok_or_else(|| unknown(id))?;
    Ok(view(engine, &state, run, lines.min(LINES_MAX) as usize))
}

fn unknown(id: Id) -> BusError {
    BusError::not_found("machine.run_unknown", format!("No background run {id}")).with_hint("machine.turns lists the runs; an ended one is kept for a week")
}

/// The runs not ended, then the last ten that did, newest first: for `machine.turns`.
pub fn list(engine: &Engine) -> Vec<View> {
    let state = state(engine);
    let going = state.runs.values().filter(|run| run.ended_at.is_none());
    let mut ended: Vec<&Run> = state.runs.values().filter(|run| run.ended_at.is_some()).collect();
    ended.sort_by(|a, b| b.ended_at.cmp(&a.ended_at));
    going.chain(ended.into_iter().take(10)).map(|run| view(engine, &state, run, 0)).collect()
}

/// Wait up to `within` for run `id` to end. Never with the store held.
pub fn wait(engine: &Engine, id: Id, within: Duration) {
    let deadline = Instant::now() + within;
    let mut state = state(engine);
    while state.runs.get(&id).is_some_and(|run| run.ended_at.is_none()) {
        let left = deadline.saturating_duration_since(Instant::now());
        if left.is_zero() || engine.is_quitting() {
            return;
        }
        // Woken by an end, or every minute at most to see whether Relay is stopping.
        state = engine.runs.ended.wait_timeout(state, left.min(Duration::from_secs(60))).unwrap_or_else(|poison| poison.into_inner()).0;
    }
}

/// Open a run's record for `session` (`None` is the person's). Its file is written by [`saved`].
pub fn open(engine: &Engine, session: Option<(Id, String)>, what: String, command: String, cwd: Option<String>, expect_minutes: Option<u32>) -> View {
    let mut state = state(engine);
    let id = state.runs.keys().next_back().copied().unwrap_or(0) + 1;
    let run = Run {
        id, session_id: session.as_ref().map(|(id, _)| *id), session: session.map(|(_, name)| name), what, command, cwd, expect_minutes,
        asked_at: crate::time::now(), ..Run::default()
    };
    state.runs.insert(id, run);
    let run = &state.runs[&id];
    view(engine, &state, run, 0)
}

/// Write the record of run `id`: after the request that changed it has committed.
pub fn saved(engine: &Engine, id: Id) {
    save(engine, id);
}

/// Whether `session` may act on run `id`: its own, or any for the person.
pub fn check(engine: &Engine, id: Id, session: Option<Id>, person: bool) -> Result<(), BusError> {
    let state = state(engine);
    let run = state.runs.get(&id).ok_or_else(|| unknown(id))?;
    if !person && run.session_id != session {
        return Err(BusError::conflict("machine.not_yours", format!("run {id} is {}'s", run.session.as_deref().unwrap_or("the person"))));
    }
    Ok(())
}

/// The process carrying out run `id` asked for its turn: it is the run's from here.
pub fn link(engine: &Engine, id: Id, ask: &crate::turns::Ask) -> Result<(), BusError> {
    let mut state = state(engine);
    let run = state.runs.get_mut(&id).ok_or_else(|| unknown(id))?;
    if run.ended_at.is_some() {
        return Err(BusError::conflict("machine.run_ended", format!("run {id} has ended")));
    }
    run.pid = ask.pid;
    run.pid_started = ask.pid.and_then(crate::turns::started);
    run.ask = RunAsk { memory_mb: ask.memory, gpu_mb: ask.gpu, kind: ask.kind.clone(), at_once: ask.at_once, alone: ask.alone };
    Ok(())
}

/// Run `id`'s turn came: its command starts.
pub fn started(engine: &Engine, id: Id) {
    let run = {
        let mut state = state(engine);
        let Some(run) = state.runs.get_mut(&id).filter(|run| run.started_at.is_none()) else { return };
        run.started_at = Some(crate::time::now());
        run.clone()
    };
    save(engine, id);
    if let Some(session) = run.session_id {
        crate::pace::run_began(engine, id, session, &run.command, run.expect_minutes);
    }
}

/// What ended a run, as its process said or as Relay found.
pub enum End {
    /// Its process said: the command's exit code or signal, and why Relay thinks it was ended
    /// (memory ran out, say), when it was.
    Said { code: Option<i32>, signal: Option<i32>, why: Option<String> },
    /// Its process is gone without a word: how it ended is not known.
    Gone(String),
}

/// Run `id` ended: keep how, wake whoever waits on it, and tell its session. Never with the store
/// held.
pub fn ended(engine: &Engine, id: Id, end: End) {
    let (run, output) = {
        let mut state = state(engine);
        let output = run_dir(&state, id).join("output.log");
        let Some(run) = state.runs.get_mut(&id).filter(|run| run.ended_at.is_none()) else { return };
        let outcome = match (&end, &run.stopping) {
            (_, Some(by)) => format!("was stopped {by}"),
            (End::Gone(why), None) => why.clone(),
            (End::Said { why: Some(why), .. }, None) => format!("was ended: {why}"),
            (End::Said { code: Some(0), .. }, None) => "finished".into(),
            (End::Said { code: Some(code), .. }, None) => format!("failed with exit code {code}"),
            (End::Said { signal: Some(signal), .. }, None) => format!("was ended by signal {signal}"),
            (End::Said { .. }, None) => "ended".into(),
        };
        if let End::Said { code, signal, .. } = end {
            (run.code, run.signal) = (code, signal);
        }
        run.ended_at = Some(crate::time::now());
        run.outcome = Some(outcome);
        (run.clone(), output)
    };
    engine.runs.ended.notify_all();
    save(engine, id);
    if let Some(session) = run.session_id {
        crate::pace::run_ended(engine, id, session, run.outcome.as_deref() == Some("finished"));
    }
    let view = get(engine, id, TOLD_LINES as u32).ok();
    engine.emit_system(ENDED, serde_json::to_value(&view).unwrap_or_default());
    crate::turns::announce(engine);
    tell(engine, &run, &output, view.map(|view| view.tail).unwrap_or_default());
}

/// Tell the session how its run ended, and the person when nobody runs to read it or it did not
/// finish well.
fn tell(engine: &Engine, run: &Run, output: &std::path::Path, tail: Vec<String>) {
    let outcome = run.outcome.as_deref().unwrap_or("ended");
    let ran = run.started_at.as_deref().and_then(|from| seconds(from, run.ended_at.as_deref()))
        .map(|s| format!(" after {}", crate::time::span(s, crate::time::Unit::Second))).unwrap_or_default();
    let last = if tail.is_empty() { String::new() } else { format!(" Its last lines:\n{}", tail.join("\n")) };
    let text = format!("Relay: your background run {} ({}) {outcome}{ran}. Its output is in {}.{last}", run.id, run.what, output.display());
    let live = run.session_id.is_some_and(|id| engine.pty(id).is_some_and(|pty| !pty.exited()) || crate::chat::is_live(engine, id));
    let notify = !live || outcome != "finished";
    let told = engine.system_write("machine.run.ended", None, None, run.session_id, json!({"run_id": run.id}), |tx, now| {
        let row = match run.session_id { Some(id) => crate::sessions::by_id(tx, id)?, None => None };
        let mut events = Vec::new();
        if notify {
            let title = format!("{} {outcome}", run.what);
            let whose = row.as_ref().map_or("Your".to_string(), |row| format!("{}'s", row.session.name));
            let body = format!("{whose} background run {} {outcome}{ran}. Output: {}", run.id, output.display());
            tx.execute(
                "INSERT INTO notifications(project_id,category,title,body,link,read,created_at) VALUES (?1,'system',?2,?3,NULL,0,?4)",
                rusqlite::params![row.as_ref().map(|row| row.session.project_id), title, body, now],
            ).bus()?;
            events.push(("notify.new".to_string(), json!({"category": "system", "title": title})));
        }
        if let Some(row) = &row {
            if let Some(message) = crate::handlers::notes::send_system_priority(tx, row.session.project_id, &row.session.name, &text, None, now)? {
                events.push(("mailbox.new".into(), serde_json::to_value(message).bus()?));
            }
        }
        Ok(((), events))
    });
    if let Err(error) = told {
        tracing::warn!(run = run.id, %error, "could not tell how a background run ended");
    }
    if let Some(id) = run.session_id {
        engine.wake(id, &text);
    }
}

/// Stop run `id`, as `by` ("by you", "by the person"): its command is asked to end, and made to
/// after [`STOP_GRACE`]. One that has not started ends here. Never with the store held.
pub fn stop(engine: &Arc<Engine>, id: Id, by: &str) -> Result<View, BusError> {
    let process = {
        let mut state = state(engine);
        let run = state.runs.get_mut(&id).ok_or_else(|| unknown(id))?;
        if run.ended_at.is_some() {
            return Ok(view(engine, &state, &state.runs[&id], 0));
        }
        run.stopping.get_or_insert_with(|| by.to_string());
        run.pid.zip(run.pid_started).filter(|(pid, at)| crate::turns::started(*pid) == Some(*at))
    };
    match process {
        Some((pid, at)) => {
            // It leads its own group, its command in it: both are asked.
            signal(pid, libc::SIGTERM);
            let weak = Arc::downgrade(engine);
            let _ = std::thread::Builder::new().name(format!("run-{id}-stop")).spawn(move || {
                std::thread::sleep(STOP_GRACE);
                let killed = crate::turns::started(pid) == Some(at);
                if killed {
                    signal(pid, libc::SIGKILL);
                }
                // Killed, or gone without a word while it waited for its turn: it ended as asked.
                // Nothing changes when its process said so itself.
                if let Some(engine) = weak.upgrade() {
                    engine.turns.take_run(id);
                    ended(&engine, id, End::Said { code: None, signal: Some(if killed { 9 } else { 15 }), why: None });
                }
            });
        }
        None => {
            engine.turns.take_run(id);
            ended(engine, id, End::Said { code: None, signal: None, why: None });
        }
    }
    get(engine, id, 0)
}

fn signal(pid: u32, signal: libc::c_int) {
    if let Ok(pid) = libc::pid_t::try_from(pid) {
        // SAFETY: a signal to a process group by number; nothing of ours is touched.
        unsafe {
            libc::killpg(pid, signal);
        }
    }
}

/// The runs of `session` not ended: what its chat's Stop leaves going.
pub fn going(engine: &Engine, session: Id) -> Vec<(Id, String)> {
    state(engine).runs.values().filter(|run| run.session_id == Some(session) && run.ended_at.is_none()).map(|run| (run.id, run.what.clone())).collect()
}

/// A session closed: its runs are stopped, since nobody is left to tell.
pub fn session_closed(engine: &Arc<Engine>, session: Id) {
    for (id, _) in going(engine, session) {
        let _ = stop(engine, id, "because its session was closed");
    }
}

/// The processes of the background runs that still go, whichever engine started them: at start,
/// recovery ends what the last engine's agents left behind, and a run is no such thing.
pub fn carriers(engine: &Engine) -> Vec<u32> {
    state(engine).runs.values().filter(|run| run.ended_at.is_none())
        .filter_map(|run| run.pid.zip(run.pid_started)).filter(|(pid, at)| crate::turns::started(*pid) == Some(*at))
        .map(|(pid, _)| pid).collect()
}

/// At start: the runs the last engine left going. One whose process still runs takes its turn
/// again; one that waited for its turn asks again by itself; one whose process is gone is told
/// to its session as lost. Reads the records and the processes: never with the store held.
pub fn restore(engine: &Arc<Engine>) {
    let (running, gone): (Vec<Run>, Vec<Run>) = {
        let state = state(engine);
        state.runs.values().filter(|run| run.ended_at.is_none()).cloned()
            .partition(|run| run.pid.zip(run.pid_started).is_some_and(|(pid, at)| crate::turns::started(pid) == Some(at)))
    };
    for run in running.into_iter().filter(|run| run.started_at.is_some()) {
        let ask = crate::turns::Ask {
            what: run.what.clone(), memory: run.ask.memory_mb, gpu: run.ask.gpu_mb, kind: run.ask.kind.clone(), at_once: run.ask.at_once,
            alone: run.ask.alone, pid: run.pid, command: Some(run.command.clone()), cwd: run.cwd.clone(), run: Some(run.id),
            expect: run.expect_minutes, ..Default::default()
        };
        engine.turns.adopt(run.session_id.zip(run.session.clone()), ask);
    }
    for run in gone {
        let why = if run.started_at.is_some() {
            "ended while Relay was restarting, and nothing said how"
        } else {
            "never started: its process was gone when Relay restarted"
        };
        ended(engine, run.id, End::Gone(why.into()));
    }
    crate::turns::nudge();
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_last_lines_of_output_are_what_a_progress_bar_says_last() {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("output.log");
        assert!(tail(&path, 5).is_empty(), "no file yet");
        std::fs::write(&path, "one\n\ntwo\n 10%\r 50%\r100%\nthree\n").unwrap();
        assert_eq!(tail(&path, 3), ["two", "100%", "three"]);
        assert_eq!(tail(&path, 0), Vec::<String>::new());
        assert_eq!(seconds("2026-12-18T10:00:00Z", Some("2026-12-18T10:31:05Z")), Some(1865));
    }
}

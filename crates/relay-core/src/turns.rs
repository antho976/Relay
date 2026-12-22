//! Turns on the machine: what `device_lease` is for a phone, for memory and graphics memory.
//!
//! Several sessions each start something that takes most of what is left (a game engine, a local
//! model, a render), and the second one ends them both. A session asks for a turn first, says what
//! it will need, and is told when there is room.
//!
//! Two ways to ask:
//! - `relay turn --memory 11 --gpu 5 -- command` waits, runs the command, and the turn lasts as
//!   long as the command does (its `pid` says so, however it ends), and then as long as the editor
//!   it left running, if it did ([`Turns::hand_over`]);
//! - `machine.claim` holds one across several steps, until `machine.release`, its time is up, or
//!   its session ends. A session asleep when its turn comes is woken.
//!
//! The rules ([`next`]), learned from a project that ran its own line for game engines:
//! - **Count what a running program will still take, not what it takes now.** An editor that has
//!   just started holds 2 GB and will hold 10: the other 8 are spoken for.
//! - First come, first served, but one that cannot fit lets smaller ones pass, or one large
//!   request stops the machine for hours. So that it is not passed for ever, a request that has
//!   waited [`AGED`] and would fit once the running ones end holds the line for [`HOLDS`].
//! - Nothing new starts while the person plays (gaming mode); who is running is told to finish.
//!
//! A turn put on hold is told so at once, with why in plain words: what it needs, what is free,
//! and what holds the rest (other turns, a model of this PC, the sessions using most), each with
//! its size. Its session gets it as mail, and its chat's status line reads it ([`hold`]).
//!
//! All of it lives in memory, behind its own lock and never the store's. The agents end with the
//! engine, so there is nothing to bring back after a restart.

use crate::engine::{Engine, IntoBus};
use crate::machine::{self, Gpu, Memory};
use relay_bus::error::BusError;
use relay_bus::ops::machine::{EndedJob, Turn as View, TurnsOut};
use relay_bus::types::Id;
use serde_json::json;
use std::sync::{Arc, Mutex, MutexGuard, OnceLock};
use std::time::{Duration, Instant};

/// Names the events carry; `machine.*` of no project, so every agent's `bus.wait` sees them.
pub const CHANGED: &str = "machine.turns.changed";
pub const GRANTED: &str = "machine.turn.granted";

/// A request this old may hold the line…
const AGED: Duration = Duration::from_secs(10 * 60);
/// …for this long, and then lets others pass again.
const HOLDS: Duration = Duration::from_secs(15 * 60);
/// How long a claim without a process lasts, by default and at most.
pub const CLAIM_MINUTES: u32 = 60;
pub const CLAIM_MAX_MINUTES: u32 = 8 * 60;
/// A claim nobody has come back for in this long stops waiting.
const WAITS_AT_MOST: Duration = Duration::from_secs(12 * 60 * 60);
/// Between looks at the machine while something waits, and while something only runs.
const LOOK: Duration = Duration::from_secs(3);
const LOOK_RUNNING: Duration = Duration::from_secs(10);
/// A turn handed to a program its command left running has this long to become what the turn was
/// for. One that then still takes next to nothing ([`LEFTOVER`], in MB) is a helper that stayed
/// behind, and gives the turn back.
const SETTLES: Duration = Duration::from_secs(5 * 60);
const LEFTOVER: f64 = 256.0;
/// Kept free whatever is asked for, as a part of the machine's memory.
const KEEP: f64 = 0.05;

/// What a running turn's program takes now, in MB: memory, graphics memory.
type Uses<'a> = dyn Fn(&Ask, Option<Id>) -> (f64, f64) + 'a;
/// A turn that just started: its session, the turn, whether the session has to be woken for it (no
/// process of its own waits), and whether its chat was told it was on hold.
type Started = (Option<Id>, View, bool, bool);

/// Something that holds memory and is not a turn: a model of this PC, a session's programs. In MB.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Holder {
    /// "the model of this PC Qwen3.5 9B", "calm-otter's programs".
    pub what: String,
    pub memory: f64,
    pub gpu: f64,
    /// When it lets go, in a few words: "unloaded after 15 minutes unused".
    pub until: Option<String>,
}

/// A turn that waits, to be told so: its session, the turn, what it is, why it waits, and whether
/// this is the first time (later ones only change what its chat's status line reads).
#[derive(Clone, Debug)]
struct Held {
    session: (Id, String),
    turn: Id,
    what: String,
    why: String,
    first: bool,
    /// The turn is a background run's: its start already said it waits.
    run: bool,
}

/// What a session asks for, in MB.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Ask {
    pub what: String,
    pub memory: f64,
    pub gpu: f64,
    /// "unreal": at most `at_once` turns of one kind run together.
    pub kind: Option<String>,
    pub at_once: Option<u32>,
    /// Nothing else that asked for a turn may run beside it (measuring speed).
    pub alone: bool,
    pub pid: Option<u32>,
    pub minutes: Option<u32>,
    pub command: Option<String>,
    pub cwd: Option<String>,
    /// The background run it is the turn of (`runs`): its process is the run's own.
    pub run: Option<Id>,
    /// How long that run is expected to take, in minutes.
    pub expect: Option<u32>,
}

#[derive(Clone, Debug)]
struct Turn {
    id: Id,
    /// `None` is the person.
    session: Option<(Id, String)>,
    ask: Ask,
    /// When `pid` started, so a reused number is not taken for it.
    pid_started: Option<u64>,
    asked: Instant,
    asked_at: String,
    granted: Option<(Instant, String)>,
    /// What the session used when its turn came: more than this is the turn's.
    baseline: (f64, f64),
    /// What it uses now. A program that reached its size and shrank may grow again, so it is
    /// always counted from here and not from its largest.
    uses: (f64, f64),
    /// Why it still waits.
    why: String,
    /// The kills counted when it started, to tell afterwards whether it was one.
    marks: Option<Marks>,
    /// The graphics card was nearly full at the last look while it ran and used it.
    card_full: bool,
    /// It belongs to a program that outlives whoever started it: nobody is there to say that it
    /// finished, so its end alone is no news.
    handed: Option<Instant>,
    /// Its session was told it is on hold, and why last ([`hold`]).
    told: Option<String>,
}

/// What the kernel had counted when a turn started.
#[derive(Clone, Debug)]
struct Marks {
    /// The agent's scope its process runs in, and what the kernel had ended there.
    scope: Option<(std::path::PathBuf, u64)>,
    /// What the kernel had ended on the whole machine.
    system: u64,
}

impl Marks {
    fn read(pid: u32) -> Marks {
        let scope = machine::scope_of(i64::from(pid)).map(|scope| {
            let killed = scope_kills(&scope);
            (scope, killed)
        });
        Marks { scope, system: system_kills() }
    }
}

fn counter(text: &str, key: &str) -> u64 {
    text.lines().find_map(|line| line.strip_prefix(key)?.strip_prefix(' ')?.trim().parse().ok()).unwrap_or(0)
}

/// Programs the kernel ended in `scope` because memory ran out, there or on the machine.
fn scope_kills(scope: &std::path::Path) -> u64 {
    counter(&std::fs::read_to_string(scope.join("memory.events")).unwrap_or_default(), "oom_kill")
}

fn system_kills() -> u64 {
    counter(&std::fs::read_to_string("/proc/vmstat").unwrap_or_default(), "oom_kill")
}

/// The share of the last ten seconds every program stalled for memory (`full avg10`).
fn memory_stalled() -> f64 {
    std::fs::read_to_string("/proc/pressure/memory").unwrap_or_default().lines()
        .find(|line| line.starts_with("full"))
        .and_then(|line| line.split_whitespace().find_map(|part| part.strip_prefix("avg10=")?.parse().ok()))
        .unwrap_or(0.0)
}

impl Turn {
    /// Memory and graphics memory it has asked for and not taken yet.
    fn to_come(&self) -> (f64, f64) {
        ((self.ask.memory - self.uses.0).max(0.0), (self.ask.gpu - self.uses.1).max(0.0))
    }
    /// Handed over a while ago to a program that takes next to nothing of what was asked for: a
    /// helper that stayed behind, not the program the turn is for.
    fn leftover(&self, now: Instant, card: bool) -> bool {
        let little = |uses: f64, asked: f64| asked <= 0.0 || uses < LEFTOVER.min(asked / 4.0);
        self.handed.is_some_and(|at| now.saturating_duration_since(at) >= SETTLES)
            && little(self.uses.0, self.ask.memory) && (little(self.uses.1, self.ask.gpu) || !card)
    }
    fn who(&self) -> &str {
        self.session.as_ref().map_or("you", |(_, name)| name)
    }
    /// Its process is still the one that asked; a claim without one lives until its time is up.
    fn alive(&self) -> bool {
        self.ask.pid.is_none_or(|pid| started(pid).is_some_and(|at| self.pid_started == Some(at)))
    }
    fn expires(&self) -> Option<Instant> {
        let (at, _) = self.granted.as_ref()?;
        (self.ask.pid.is_none() && self.ask.run.is_none()).then(|| *at + Duration::from_secs(u64::from(self.ask.minutes.unwrap_or(CLAIM_MINUTES)) * 60))
    }
    fn view(&self, position: Option<u32>) -> View {
        View {
            turn_id: self.id,
            session: self.session.as_ref().map(|(_, name)| name.clone()),
            what: self.ask.what.clone(),
            state: if self.granted.is_some() { "running" } else { "waiting" }.into(),
            memory_mb: self.ask.memory,
            gpu_mb: self.ask.gpu,
            kind: self.ask.kind.clone(),
            asked_at: self.asked_at.clone(),
            granted_at: self.granted.as_ref().map(|(_, at)| at.clone()),
            position,
            why: self.granted.is_none().then(|| self.why.clone()),
            expires_in_s: self.expires().map(|at| at.saturating_duration_since(Instant::now()).as_secs()),
            command: self.ask.command.clone(),
            cwd: self.ask.cwd.clone(),
            run_id: self.ask.run,
            expect_minutes: self.ask.expect,
        }
    }

    /// Why it was ended, or `None` when it finished or was stopped on purpose. `signal` is what
    /// its `relay turn` saw; `None` with `watched` false is that nothing lived to say.
    fn why_ended(&self, signal: Option<i32>, watched: bool) -> Option<String> {
        let killed_here = self.marks.as_ref().and_then(|marks| marks.scope.as_ref()).is_some_and(|(scope, before)| scope_kills(scope) > *before);
        let killed_anywhere = self.marks.as_ref().is_some_and(|marks| system_kills() > marks.system);
        let killed = signal == Some(9) || !watched;
        if killed_here && killed_anywhere || killed && (killed_anywhere || memory_stalled() >= 10.0) {
            return Some("the machine ran out of memory, and the system ended it".into());
        }
        if killed_here {
            return Some("it reached its session's memory limit".into());
        }
        if self.handed.is_some() && !watched {
            return None;
        }
        if self.card_full && (signal.is_some() || !watched) {
            return Some("the graphics card's memory was full".into());
        }
        match signal {
            _ if !watched => Some("it ended without a word: the program that watched it was ended too".into()),
            // Stopped on purpose: by its session, the terminal, or a pipe it wrote to closing.
            None | Some(1 | 2 | 13 | 15) => None,
            Some(9) => Some("something ended it (SIGKILL)".into()),
            Some(11) => Some("it crashed (SIGSEGV)".into()),
            Some(6) => Some("it gave up (SIGABRT)".into()),
            Some(other) => Some(format!("signal {other} ended it")),
        }
    }
}

/// What can be given out now, in MB.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Room {
    pub memory: f64,
    pub memory_total: f64,
    /// `None` where graphics memory cannot be read: it is then not counted.
    pub gpu: Option<(f64, f64)>,
}

impl Room {
    pub fn read(gpu: Option<&Gpu>) -> Option<Room> {
        let memory = Memory::read()?;
        Some(Room { memory: memory.available, memory_total: memory.total, gpu: gpu.map(|gpu| (gpu.free, gpu.total)) })
    }
}

fn gb(mb: f64) -> String {
    format!("{:.1} GB", mb.max(0.0) / 1024.0)
}

/// Why a turn that can start waits for an instant: another started first in the same look.
pub const STARTING: &str = "starting in a moment";

/// Whether `why` is a turn on hold, rather than one about to start.
pub fn on_hold(why: &str) -> bool {
    !why.is_empty() && why != STARTING
}

/// What holds the memory (`gpu` false) or the graphics memory a turn waits for, biggest first:
/// the running turns, with what they will still take, and `others`. Under 256 MB is not named.
fn holding(running: &[&Turn], others: &[Holder], gpu: bool) -> String {
    let pick = |pair: (f64, f64)| if gpu { pair.1 } else { pair.0 };
    let mut held: Vec<(f64, String)> = running.iter().map(|turn| {
        let (now, more) = (pick(turn.uses), pick(turn.to_come()));
        let whose = match turn.who() { "you" => "your".to_string(), who => format!("{who}'s") };
        let more = if more >= 256.0 { format!(" now, {} more to come", gb(more)) } else { String::new() };
        (now + pick(turn.to_come()), format!("{whose} {} (turn {}): {}{more}", turn.ask.what, turn.id, gb(now)))
    }).collect();
    held.extend(others.iter().map(|other| {
        let mb = if gpu { other.gpu } else { other.memory };
        let until = other.until.as_ref().map(|until| format!(", {until}")).unwrap_or_default();
        (mb, format!("{}: {}{until}", other.what, gb(mb)))
    }));
    held.retain(|(mb, _)| *mb >= 256.0);
    held.sort_by(|a, b| b.0.total_cmp(&a.0));
    let named: Vec<String> = held.into_iter().take(4).map(|(_, what)| what).collect();
    if named.is_empty() { String::new() } else { format!(". Held by: {}", named.join("; ")) }
}

/// Why `ask` cannot start now, given what runs and what else holds memory; `None` when it can.
fn blocked(ask: &Ask, running: &[&Turn], room: &Room, others: &[Holder]) -> Option<String> {
    if let Some(alone) = running.iter().find(|turn| turn.ask.alone) {
        return Some(format!("{} has the machine alone for {}", alone.who(), alone.ask.what));
    }
    if ask.alone {
        if let Some(turn) = running.first() {
            return Some(format!("wants the machine alone; {} is running {}", turn.who(), turn.ask.what));
        }
    }
    if let Some(kind) = &ask.kind {
        let same: Vec<_> = running.iter().filter(|turn| turn.ask.kind.as_ref() == Some(kind)).collect();
        // The stricter of the two limits holds: a turn that allowed one beside it meant it.
        let limit = same.iter().filter_map(|turn| turn.ask.at_once).chain(ask.at_once).min();
        if limit.is_some_and(|limit| same.len() >= limit as usize) {
            let names: Vec<&str> = same.iter().map(|turn| turn.who()).collect();
            return Some(format!("{} of {kind} at once; running now: {}", limit.unwrap_or(1), names.join(", ")));
        }
    }
    let (memory, gpu) = running.iter().map(|turn| turn.to_come()).fold((0.0, 0.0), |a, b| (a.0 + b.0, a.1 + b.1));
    let spare = room.memory - memory - room.memory_total * KEEP;
    if ask.memory > spare {
        return Some(format!("needs {} of memory and {} is to spare{}", gb(ask.memory), gb(spare), holding(running, others, false)));
    }
    if let Some((free, _)) = room.gpu {
        if ask.gpu > 0.0 && ask.gpu > free - gpu {
            return Some(format!("needs {} of graphics memory and {} is to spare{}", gb(ask.gpu), gb(free - gpu), holding(running, others, true)));
        }
    }
    None
}

/// Would `ask` fit if every running turn ended and gave back what it uses?
fn fits_when_they_end(ask: &Ask, running: &[&Turn], room: &Room) -> bool {
    let (memory, gpu) = running.iter().fold((0.0, 0.0), |sum, turn| (sum.0 + turn.uses.0, sum.1 + turn.uses.1));
    blocked(ask, &[], &Room { memory: room.memory + memory, gpu: room.gpu.map(|(free, total)| (free + gpu, total)), ..*room }, &[]).is_none()
}

/// The waiting turn to start next, and why each of the others waits, in line order. `waiting` is
/// in the order they asked.
fn next(waiting: &[&Turn], running: &[&Turn], room: &Room, others: &[Holder], playing: bool, now: Instant) -> (Option<usize>, Vec<String>) {
    let mut why = Vec::with_capacity(waiting.len());
    let mut chosen = None;
    let mut held_by: Option<&str> = None;
    for (at, turn) in waiting.iter().enumerate() {
        if playing {
            why.push("the person is playing a game; it starts by itself afterwards".into());
            continue;
        }
        if let Some(reason) = blocked(&turn.ask, running, room, others) {
            let waited = now.saturating_duration_since(turn.asked);
            if held_by.is_none() && waited >= AGED && waited < AGED + HOLDS && fits_when_they_end(&turn.ask, running, room) {
                held_by = Some(turn.who());
            }
            why.push(reason);
        } else if let Some(who) = held_by {
            why.push(format!("{who} has waited longest and is next"));
        } else if chosen.is_none() {
            chosen = Some(at);
            why.push(String::new());
        } else {
            why.push(STARTING.into());
        }
    }
    (chosen, why)
}

#[derive(Default)]
struct State {
    turns: Vec<Turn>,
    last: Id,
    playing: bool,
    /// Newest first, at most [`ENDED_KEPT`].
    ended: std::collections::VecDeque<EndedJob>,
}

const ENDED_KEPT: usize = 10;

static WORKER: OnceLock<std::thread::Thread> = OnceLock::new();

/// The turns of one engine.
#[derive(Default)]
pub struct Turns {
    state: Mutex<State>,
}

impl Turns {
    fn lock(&self) -> MutexGuard<'_, State> {
        self.state.lock().unwrap_or_else(|poison| poison.into_inner())
    }

    /// Ask for a turn. Refused when it could never fit; otherwise it waits until [`Turns::look`]
    /// grants it, which the caller does at once. Asking again from the same process is the same
    /// turn, so a caller that lost its connection may ask again; `true` says it is a new one.
    pub fn ask(&self, session: Option<(Id, String)>, ask: Ask, room: &Room) -> Result<(Id, bool), BusError> {
        let most = room.memory_total * (1.0 - KEEP);
        if ask.memory > most {
            return Err(BusError::invalid("machine.too_big", format!("{} of memory can never be free here: the machine has {}", gb(ask.memory), gb(room.memory_total)))
                .with_hint("ask for what the program really takes; the Resources panel and app.resources.get show it"));
        }
        if let Some((_, total)) = room.gpu.filter(|(_, total)| ask.gpu > *total) {
            return Err(BusError::invalid("machine.too_big", format!("{} of graphics memory can never be free here: the card has {}", gb(ask.gpu), gb(total))));
        }
        let mut state = self.lock();
        let started = ask.pid.and_then(started);
        if let Some(turn) = state.turns.iter().find(|turn| ask.pid.is_some() && turn.ask.pid == ask.pid && turn.pid_started == started) {
            return Ok((turn.id, false));
        }
        state.last += 1;
        let id = state.last;
        state.turns.push(Turn {
            id, session, ask, pid_started: started, asked: Instant::now(), asked_at: crate::time::now(),
            granted: None, baseline: (0.0, 0.0), uses: (0.0, 0.0), why: STARTING.into(), marks: None, card_full: false, handed: None, told: None,
        });
        Ok((id, true))
    }

    /// Let a turn that runs belong to the process it was asked for, started since.
    pub fn hand_over(&self, id: Id, session: Option<Id>, ask: Ask) -> Result<Id, BusError> {
        let invalid = |message: String| BusError::invalid("machine.claim", message);
        let pid = ask.pid.ok_or_else(|| invalid("say which process the turn is for (`pid`)".into()))?;
        let at = started(pid).ok_or_else(|| invalid(format!("no process {pid} is running")))?;
        let mut state = self.lock();
        let turn = state.turns.iter_mut().find(|turn| turn.id == id && turn.session.as_ref().map(|(id, _)| *id) == session)
            .ok_or_else(|| BusError::conflict("machine.not_yours", format!("turn {id} is not yours, or has ended")))?;
        if turn.granted.is_none() {
            return Err(BusError::conflict("machine.claim", format!("turn {id} has not come yet")));
        }
        // A background run's is no longer the run's: its command has ended, and it with it.
        turn.ask = Ask { pid: Some(pid), command: ask.command, cwd: ask.cwd, run: ask.run, expect: ask.run.and(turn.ask.expect), ..turn.ask.clone() };
        turn.pid_started = Some(at);
        // Counted from its own process now, not from what the session used before.
        turn.baseline = (0.0, 0.0);
        turn.marks = Some(Marks::read(pid));
        turn.handed = Some(Instant::now());
        Ok(id)
    }

    /// Give turns back; returns how many there were. `which` is asked of each turn's id, session
    /// and whether it is a background run's.
    pub fn release(&self, which: impl Fn(Id, Option<Id>, bool) -> bool) -> usize {
        let mut state = self.lock();
        let before = state.turns.len();
        state.turns.retain(|turn| !which(turn.id, turn.session.as_ref().map(|(id, _)| *id), turn.ask.run.is_some()));
        before - state.turns.len()
    }

    /// The turn of background run `run`, as `machine.turns` shows it.
    pub fn of_run(&self, run: Id) -> Option<View> {
        self.lock().turns.iter().find(|turn| turn.ask.run == Some(run)).map(|turn| turn.view(None))
    }

    /// Take out the turn of background run `run`: it ended, or was stopped. Whether it had one.
    pub fn take_run(&self, run: Id) -> bool {
        self.take_run_turn(run).is_some()
    }

    fn take_run_turn(&self, run: Id) -> Option<Turn> {
        let mut state = self.lock();
        let at = state.turns.iter().position(|turn| turn.ask.run == Some(run))?;
        let turn = state.turns.remove(at);
        drop(state);
        nudge();
        Some(turn)
    }

    /// A background run's process that kept running while Relay restarted takes its turn again,
    /// running from now.
    pub fn adopt(&self, session: Option<(Id, String)>, ask: Ask) {
        let mut state = self.lock();
        state.last += 1;
        let id = state.last;
        let pid_started = ask.pid.and_then(started);
        let marks = ask.pid.map(Marks::read);
        let now = crate::time::now();
        state.turns.push(Turn {
            id, session, ask, pid_started, asked: Instant::now(), asked_at: now.clone(), granted: Some((Instant::now(), now)),
            baseline: (0.0, 0.0), uses: (0.0, 0.0), why: String::new(), marks, card_full: false, handed: None, told: None,
        });
    }

    /// Running first, then the line.
    /// What `machine.turns` answers without the runs ([`listed`] adds them).
    pub fn list(&self) -> TurnsOut {
        let state = self.lock();
        let mut line = 0;
        let mut turns: Vec<View> = state.turns.iter().filter(|turn| turn.granted.is_some()).map(|turn| turn.view(None)).collect();
        turns.extend(state.turns.iter().filter(|turn| turn.granted.is_none()).map(|turn| {
            line += 1;
            turn.view(Some(line))
        }));
        TurnsOut { turns, playing: state.playing, ended: state.ended.iter().cloned().collect(), runs: Vec::new() }
    }

    /// Take a turn whose command has ended, if it is `session`'s (or anyone's, for the person).
    fn take(&self, id: Id, session: Option<Id>, person: bool) -> Result<Option<Turn>, BusError> {
        let mut state = self.lock();
        let Some(at) = state.turns.iter().position(|turn| turn.id == id) else { return Ok(None) };
        if !person && state.turns[at].session.as_ref().map(|(id, _)| *id) != session {
            return Err(BusError::conflict("machine.not_yours", format!("turn {id} is not yours")));
        }
        Ok(Some(state.turns.remove(at)))
    }

    /// A session's turns whose process is gone, taken out: it ended, and they with it.
    fn take_gone(&self, session: Id) -> Vec<Turn> {
        let mut state = self.lock();
        let (gone, kept): (Vec<Turn>, Vec<Turn>) = std::mem::take(&mut state.turns).into_iter()
            .partition(|turn| turn.session.as_ref().is_some_and(|(id, _)| *id == session) && (turn.granted.is_some() || turn.ask.run.is_some()) && !turn.alive());
        state.turns = kept;
        gone
    }

    /// A session's claims without a process of their own: they end with it.
    pub fn release_claims(&self, session: Id) -> usize {
        let mut state = self.lock();
        let before = state.turns.len();
        state.turns.retain(|turn| turn.ask.pid.is_some() || turn.session.as_ref().is_none_or(|(id, _)| *id != session));
        before - state.turns.len()
    }

    fn remember(&self, job: EndedJob) {
        let mut state = self.lock();
        state.ended.push_front(job);
        state.ended.truncate(ENDED_KEPT);
    }

    pub fn get(&self, id: Id) -> Option<View> {
        self.list().turns.into_iter().find(|turn| turn.turn_id == id)
    }

    /// The sessions a turn of theirs waits for.
    pub fn waiting(&self) -> Vec<Id> {
        self.lock().turns.iter().filter(|turn| turn.granted.is_none()).filter_map(|turn| turn.session.as_ref().map(|(id, _)| *id)).collect()
    }

    /// The person plays: nothing new starts.
    pub fn is_playing(&self) -> bool {
        self.lock().playing
    }

    fn is_empty(&self) -> bool {
        self.lock().turns.is_empty()
    }

    /// Drop the turns whose process has ended or whose time is up, then start what fits. Returns
    /// the turns that just started, the running ones whose process went without its `relay turn`
    /// saying so, and whether anything changed.
    fn look(&self, room: Option<&Room>, others: &[Holder], uses: &Uses) -> (Vec<Started>, Vec<Turn>, Vec<Held>, bool) {
        let mut state = self.lock();
        let now = Instant::now();
        let before = state.turns.len();
        let mut gone = Vec::new();
        state.turns.retain(|turn| {
            let keep = turn.alive() && turn.expires().is_none_or(|at| at > now) && (turn.granted.is_some() || now.saturating_duration_since(turn.asked) < WAITS_AT_MOST);
            // A background run's record waits on its process, started or not: it is told either way.
            if !turn.alive() && (turn.granted.is_some() || turn.ask.run.is_some()) {
                gone.push(turn.clone());
            }
            keep
        });
        let mut changed = state.turns.len() != before;
        let card = machine::gpu();
        for turn in state.turns.iter_mut().filter(|turn| turn.granted.is_some()) {
            let now = uses(&turn.ask, turn.session.as_ref().map(|(id, _)| *id));
            turn.uses = ((now.0 - turn.baseline.0).max(0.0), (now.1 - turn.baseline.1).max(0.0));
            turn.card_full = turn.uses.1 > 256.0 && card.as_ref().is_some_and(|card| card.free < card.total * 0.03);
        }
        let running = state.turns.len();
        state.turns.retain(|turn| !turn.leftover(now, card.is_some()));
        changed |= state.turns.len() != running;
        let mut started = Vec::new();
        while let Some(room) = room {
            let playing = state.playing;
            let (chosen, why) = {
                let (running, waiting): (Vec<&Turn>, Vec<&Turn>) = state.turns.iter().partition(|turn| turn.granted.is_some());
                let (chosen, why) = next(&waiting, &running, room, others, playing, now);
                (chosen.map(|at| waiting[at].id), why)
            };
            for (turn, why) in state.turns.iter_mut().filter(|turn| turn.granted.is_none()).zip(why) {
                changed |= !why.is_empty() && turn.why != why && coarse(&turn.why) != coarse(&why);
                turn.why = why;
            }
            let Some(turn) = chosen.and_then(|id| state.turns.iter_mut().find(|turn| turn.id == id)) else { break };
            turn.granted = Some((now, crate::time::now()));
            if turn.ask.pid.is_none() {
                turn.baseline = uses(&turn.ask, turn.session.as_ref().map(|(id, _)| *id));
            }
            turn.marks = turn.ask.pid.map(Marks::read);
            started.push((turn.session.as_ref().map(|(id, _)| *id), turn.view(None), turn.ask.pid.is_none(), turn.told.take().is_some()));
            changed = true;
        }
        // What waits now is on hold: its session is told once, and again only when why changes
        // in more than its numbers.
        let mut held = Vec::new();
        for turn in state.turns.iter_mut().filter(|turn| turn.granted.is_none() && on_hold(&turn.why)) {
            let (Some(session), news) = (&turn.session, turn.told.as_deref().is_none_or(|told| coarse(told) != coarse(&turn.why))) else { continue };
            if news {
                held.push(Held { session: session.clone(), turn: turn.id, what: turn.ask.what.clone(), why: turn.why.clone(), first: turn.told.is_none(), run: turn.ask.run.is_some() });
                turn.told = Some(turn.why.clone());
            }
        }
        (started, gone, held, changed)
    }

    /// The sessions with a turn running, when the person has just started to play.
    fn play(&self, playing: bool) -> Vec<(Id, String)> {
        let mut state = self.lock();
        let began = playing && !state.playing;
        state.playing = playing;
        if !began {
            return Vec::new();
        }
        state.turns.iter().filter(|turn| turn.granted.is_some())
            .filter_map(|turn| turn.session.as_ref().map(|(id, _)| (*id, turn.ask.what.clone()))).collect()
    }
}

/// A reason without its numbers: they move every few seconds and are not news.
fn coarse(why: &str) -> String {
    why.chars().filter(|c| !c.is_ascii_digit() && *c != '.').collect()
}

/// When a process started, in clock ticks since boot: with its number, its identity.
pub fn started(pid: u32) -> Option<u64> {
    let stat = std::fs::read_to_string(format!("/proc/{pid}/stat")).ok()?;
    let mut fields = stat.rsplit_once(") ")?.1.split_whitespace();
    // A zombie has ended; only its parent has not looked yet.
    if fields.next()? == "Z" {
        return None;
    }
    fields.nth(18)?.parse().ok()
}

/// What a turn uses now: its process and what that started, or all its session does.
fn uses_now(engine: &Engine, gpu: Option<&Gpu>, ask: &Ask, session: Option<Id>) -> (f64, f64) {
    if let Some(pid) = ask.pid {
        return machine::tree_usage(i64::from(pid), gpu);
    }
    session.and_then(|id| engine.pty(id).map(|pty| pty.pid()).or_else(|| crate::chat::pid(engine, id)))
        .and_then(|pid| machine::session_usage(i64::from(pid), gpu))
        .map_or((0.0, 0.0), |usage| (usage.memory, usage.gpu))
}

/// Look at the machine and start what fits. Asks the graphics card, so never with the store held.
pub fn look(engine: &Arc<Engine>) {
    let turns = &engine.turns;
    if turns.is_empty() {
        return;
    }
    let waits = turns.lock().turns.iter().any(|turn| turn.granted.is_none());
    let gpu = if waits { machine::refresh_gpu() } else { machine::gpu() };
    let room = if waits { Room::read(gpu.as_deref()) } else { None };
    let others = if waits { others(engine, gpu.as_deref()) } else { Vec::new() };
    let (started, gone, held, changed) = turns.look(room.as_ref(), &others, &|ask, session| uses_now(engine, gpu.as_deref(), ask, session));
    for turn in gone {
        went(engine, turn);
    }
    for held in held {
        hold(engine, &held);
    }
    for (session, turn, wake, held) in started {
        if let (Some(id), true) = (session, held) {
            crate::chat::hold_note(engine, id, "");
            crate::pace::turn_came(engine, id);
        }
        if let Some(run) = turn.run_id {
            crate::runs::started(engine, run);
        }
        engine.emit_system(GRANTED, serde_json::to_value(&turn).unwrap_or_default());
        // A process is waiting on its own turn. A session that claimed one may have gone to sleep.
        if let (Some(id), true) = (session, wake) {
            engine.wake(id, &format!("Relay: your turn on the machine has come (turn {}, {}). Release it with machine.release when you are done.", turn.turn_id, turn.what));
        }
    }
    if changed {
        announce(engine);
    }
}

/// What holds memory besides the turns: the model of this PC, and the sessions whose programs
/// take the most (a session with a turn running is named by its turn). Read only while a turn
/// waits.
fn others(engine: &Engine, gpu: Option<&Gpu>) -> Vec<Holder> {
    let mut others = Vec::new();
    if let Some((name, pid, minutes)) = crate::local_models::held(engine) {
        let (memory, gpu) = machine::tree_usage(i64::from(pid), gpu);
        let until = match minutes {
            0 => "kept until it is unloaded in Settings (Models on this PC)".to_string(),
            minutes => format!("unloaded after {minutes} minutes unused, or at once with Unload in Settings (Models on this PC)"),
        };
        others.push(Holder { what: format!("the model of this PC {name}"), memory, gpu, until: Some(until) });
    }
    let running: Vec<Id> = engine.turns.lock().turns.iter().filter(|turn| turn.granted.is_some()).filter_map(|turn| turn.session.as_ref().map(|(id, _)| *id)).collect();
    let names = engine.session_pids();
    let mut sessions: Vec<Holder> = engine.agent_pids().into_iter().filter(|(id, _)| !running.contains(id))
        .filter_map(|(_, pid)| {
            let usage = machine::session_usage(i64::from(pid), gpu)?;
            Some(Holder { what: format!("{}'s programs", names.get(&pid)?), memory: usage.memory, gpu: usage.gpu, until: None })
        })
        .filter(|holder| holder.memory >= 1024.0 || holder.gpu >= 1024.0)
        .collect();
    sessions.sort_by(|a, b| (b.memory + b.gpu).total_cmp(&(a.memory + a.gpu)));
    others.extend(sessions.into_iter().take(2));
    others
}

/// Tell a session its turn is on hold, and why: as mail the first time (a background run's start
/// said so already), and on its chat's status line each time why changes.
fn hold(engine: &Engine, held: &Held) {
    let (id, name) = &held.session;
    let short = held.why.split(". Held by:").next().unwrap_or(&held.why);
    crate::chat::hold_note(engine, *id, &format!("{} {short}", held.what));
    if !held.first || held.run {
        return;
    }
    let text = format!("Relay: {} (turn {}) is on hold: {}. It starts by itself when there is room, and its command's output says so; `relay q machine.turns` shows the line.", held.what, held.turn, held.why);
    let told = engine.system_write("machine.hold", None, None, Some(*id), json!({"turn_id": held.turn}), |tx, now| {
        let mut events = Vec::new();
        if let Some(row) = crate::sessions::by_id(tx, *id)? {
            if let Some(message) = crate::handlers::notes::send_system_priority(tx, row.session.project_id, name, &text, None, now)? {
                events.push(("mailbox.new".into(), serde_json::to_value(message).bus()?));
            }
        }
        Ok(((), events))
    });
    if let Err(error) = told {
        tracing::warn!(turn = held.turn, %error, "could not tell a session its turn is on hold");
    }
}

/// A turn that was ended, and why: told with [`tell`].
pub struct Ending {
    turn: Turn,
    signal: Option<i32>,
    why: String,
}

impl Ending {
    pub fn why(&self) -> &str {
        &self.why
    }
}

/// The command of a turn has ended (`machine.ended`): take its turn, and say why when it was
/// ended rather than finished. Reads the kernel's counters: never with the store held.
pub fn report(engine: &Engine, id: Id, session: Option<Id>, person: bool, signal: Option<i32>) -> Result<Option<Ending>, BusError> {
    let Some(turn) = engine.turns.take(id, session, person)? else { return Ok(None) };
    announce(engine);
    nudge();
    let why = turn.granted.as_ref().and_then(|_| turn.why_ended(signal, true));
    Ok(why.map(|why| Ending { turn, signal, why }))
}

/// The process of background run `run` said how its command ended: its turn goes back, and why
/// it was ended rather than finished, when it was. Reads the kernel's counters: never with the
/// store held.
pub fn report_run(engine: &Engine, run: Id, signal: Option<i32>) -> Option<String> {
    let turn = engine.turns.take_run_turn(run)?;
    announce(engine);
    turn.granted.as_ref().and_then(|_| turn.why_ended(signal, true))
}

/// A session's agent ended: its jobs whose process went with it were ended too.
pub fn session_gone(engine: &Engine, session: Id) {
    for turn in engine.turns.take_gone(session) {
        went(engine, turn);
    }
}

/// The process of `turn` went without saying how its command ended: a background run's record
/// ends with it, any other turn is told by itself.
fn went(engine: &Engine, turn: Turn) {
    let Some(run) = turn.ask.run else { return ended(engine, turn, None, false) };
    let end = match turn.granted {
        Some(_) => crate::runs::End::Said { code: None, signal: None, why: turn.why_ended(None, false) },
        None => crate::runs::End::Gone("never started: the process that waited for its turn is gone".into()),
    };
    crate::runs::ended(engine, run, end);
}

/// Tell the session and the person that `turn` was ended and why, with how to start it again.
fn ended(engine: &Engine, turn: Turn, signal: Option<i32>, watched: bool) {
    if let Some(why) = turn.why_ended(signal, watched) {
        tell(engine, Ending { turn, signal, why });
    }
}

/// Tell the session and the person, and keep it in `machine.turns`' `ended`.
pub fn tell(engine: &Engine, ending: Ending) {
    let Ending { turn, signal, why } = ending;
    let job = EndedJob {
        turn_id: turn.id, session: turn.session.as_ref().map(|(_, name)| name.clone()), what: turn.ask.what.clone(),
        command: turn.ask.command.clone(), cwd: turn.ask.cwd.clone(), memory_mb: turn.ask.memory, gpu_mb: turn.ask.gpu,
        ended_at: crate::time::now(), signal, why: why.clone(),
    };
    engine.turns.remember(job.clone());
    let again = again(&turn.ask);
    let session = turn.session.as_ref().map(|(id, _)| *id);
    let told = engine.system_write("machine.ended", None, None, session, json!({"turn_id": turn.id, "why": why}), |tx, now| {
        let row = match session { Some(id) => crate::sessions::by_id(tx, id)?, None => None };
        let mut events = Vec::new();
        let who = row.as_ref().map_or("Your", |row| row.session.name.as_str());
        let title = format!("{} was ended", turn.ask.what);
        let body = format!("{who}{} {}: {why}.", if row.is_some() { "'s" } else { "" }, turn.ask.what);
        tx.execute(
            "INSERT INTO notifications(project_id,category,title,body,link,read,created_at) VALUES (?1,'system',?2,?3,NULL,0,?4)",
            rusqlite::params![row.as_ref().map(|row| row.session.project_id), title, body, now],
        ).bus()?;
        events.push(("notify.new".to_string(), json!({"category": "system", "title": title})));
        if let Some(row) = &row {
            let text = format!("Your {} (turn {}) was ended: {why}. {again}", turn.ask.what, turn.id);
            if let Some(message) = crate::handlers::notes::send_system_priority(tx, row.session.project_id, &row.session.name, &text, None, now)? {
                events.push(("mailbox.new".into(), serde_json::to_value(message).bus()?));
            }
        }
        Ok(((), events))
    });
    if let Err(error) = told {
        tracing::warn!(turn = turn.id, %error, "could not tell that a job was ended");
    }
    if let Some(id) = session {
        engine.wake(id, &format!("Relay: your {} was ended: {why}. {again}", turn.ask.what));
    }
    announce(engine);
}

/// How to start a job again, as the session started it. The folder is named, not `cd`'d to on
/// the same line: `relay` after a `cd` runs inside Claude Code's sandbox, which cannot reach Relay.
fn again(ask: &Ask) -> String {
    let Some(command) = &ask.command else {
        return "Ask for another turn when you start it again.".into();
    };
    let gb = |mb: f64| format!("{}", (mb / 1024.0 * 10.0).round() / 10.0);
    let mut line = format!("relay turn --memory {}", gb(ask.memory));
    if ask.gpu > 0.0 {
        line.push_str(&format!(" --gpu {}", gb(ask.gpu)));
    }
    line.push_str(&format!(" --for {} -- {command}", quote(&ask.what)));
    match &ask.cwd {
        Some(cwd) => format!("To start it again (it waits for room), from the folder {cwd}: {line}"),
        None => format!("To start it again (it waits for room): {line}"),
    }
}

/// `word` as one shell word.
pub fn quote(word: &str) -> String {
    if !word.is_empty() && word.chars().all(|c| c.is_ascii_alphanumeric() || "-_./=:,+@%".contains(c)) {
        word.to_string()
    } else {
        format!("'{}'", word.replace('\'', "'\\''"))
    }
}

/// `machine.turns`' answer: the turns, and the background runs.
pub fn listed(engine: &Engine) -> TurnsOut {
    TurnsOut { runs: crate::runs::list(engine), ..engine.turns.list() }
}

pub fn announce(engine: &Engine) {
    engine.emit_system(CHANGED, serde_json::to_value(listed(engine)).unwrap_or_default());
}

/// Gaming mode went on or off. On: nothing new starts, and whoever runs something is told, since
/// only they can end it without losing work. Off: the line goes on by itself.
pub fn playing(engine: &Arc<Engine>, playing: bool, until: Option<&str>) {
    let running = engine.turns.play(playing);
    crate::local_models::settings_changed(engine);
    for (id, what) in running {
        let until = until.map(|at| format!(" until {at}")).unwrap_or_default();
        let text = format!("The person is playing a game now{until}. Please finish {what} in the next 5 minutes, save what you need and end it (an editor open for you too: save, then close it, as it holds the graphics memory): the turn goes back by itself, and you can ask for another, which starts when they are done.");
        let told = engine.system_write("machine.playing", None, None, Some(id), json!({"what": what}), |tx, now| {
            let mut events = Vec::new();
            if let Some(row) = crate::sessions::by_id(tx, id)? {
                if let Some(message) = crate::handlers::notes::send_system_priority(tx, row.session.project_id, &row.session.name, &text, None, now)? {
                    events.push(("mailbox.new".into(), serde_json::to_value(message).bus()?));
                }
            }
            Ok(((), events))
        });
        if let Err(error) = told {
            tracing::warn!(session_id = id, %error, "could not tell a session that the person is playing");
        }
        engine.wake(id, &format!("Relay: {text}"));
    }
    if !engine.turns.is_empty() {
        announce(engine);
    }
    nudge();
}

/// Have the worker look now.
pub fn nudge() {
    if let Some(worker) = WORKER.get() {
        worker.unpark();
    }
}

/// The worker that keeps the line moving. Parked while nobody holds or waits for a turn.
pub fn spawn_worker(engine: &Arc<Engine>) {
    if WORKER.get().is_some() {
        return;
    }
    let weak = Arc::downgrade(engine);
    let spawned = std::thread::Builder::new().name("machine-turns".into()).spawn(move || {
        loop {
            let Some(engine) = weak.upgrade() else { return };
            if engine.is_quitting() {
                return;
            }
            look(&engine);
            let rest = {
                let state = engine.turns.lock();
                let waits = state.turns.iter().any(|turn| turn.granted.is_none()) && !state.playing;
                if state.turns.is_empty() { None } else if waits { Some(LOOK) } else { Some(LOOK_RUNNING) }
            };
            drop(engine);
            match rest {
                Some(rest) => std::thread::park_timeout(rest),
                None => std::thread::park(),
            }
        }
    });
    match spawned {
        Ok(handle) => {
            let _ = WORKER.set(handle.thread().clone());
        }
        Err(error) => tracing::warn!(error = %error, "could not start the worker that gives out turns"),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const GB: f64 = 1024.0;
    const ROOM: Room = Room { memory: 20.0 * GB, memory_total: 30.0 * GB, gpu: Some((11.0 * GB, 12.0 * GB)) };

    fn ask(memory: f64, gpu: f64) -> Ask {
        Ask { what: "the editor".into(), memory: memory * GB, gpu: gpu * GB, ..Ask::default() }
    }
    fn turn(id: Id, ask: Ask, waited: Duration) -> Turn {
        Turn {
            id, session: Some((id, format!("s{id}"))), ask, pid_started: None, asked: Instant::now() - waited, asked_at: String::new(),
            granted: None, baseline: (0.0, 0.0), uses: (0.0, 0.0), why: String::new(), marks: None, card_full: false, handed: None, told: None,
        }
    }
    fn running(id: Id, ask: Ask, uses: (f64, f64)) -> Turn {
        Turn { granted: Some((Instant::now(), String::new())), uses: (uses.0 * GB, uses.1 * GB), ..turn(id, ask, Duration::ZERO) }
    }
    fn pick(waiting: &[Turn], running: &[Turn], room: &Room) -> (Option<Id>, Vec<String>) {
        let waiting: Vec<&Turn> = waiting.iter().collect();
        let (chosen, why) = next(&waiting, &running.iter().collect::<Vec<_>>(), room, &[], false, Instant::now());
        (chosen.map(|at| waiting[at].id), why)
    }

    /// Only a job that was ended is news; one stopped on purpose is not, and a crash says which.
    #[test]
    fn why_a_job_ended_is_said_only_when_it_was_ended() {
        let job = running(1, ask(1.0, 2.0), (0.5, 1.5));
        assert_eq!(job.why_ended(None, true), None, "it finished");
        assert_eq!(job.why_ended(Some(15), true), None, "stopped on purpose");
        assert_eq!(job.why_ended(Some(11), true).as_deref(), Some("it crashed (SIGSEGV)"));
        let full = Turn { card_full: true, ..job };
        assert_eq!(full.why_ended(Some(6), true).as_deref(), Some("the graphics card's memory was full"));
        assert_eq!(full.why_ended(None, true), None, "a full card is no news when nothing ended it");
        assert!(full.why_ended(None, false).is_some(), "what watched it went too");
        let editor = Turn { handed: Some(Instant::now()), ..full };
        assert_eq!(editor.why_ended(None, false), None, "nobody watches an editor, and people close them");
        let line = again(&Ask { command: Some("UnrealEditor 'My Game.uproject' -game".into()), cwd: Some("/w/it's".into()), ..ask(11.0, 5.2) });
        assert_eq!(line, "To start it again (it waits for room), from the folder /w/it's: relay turn --memory 11 --gpu 5.2 --for 'the editor' -- UnrealEditor 'My Game.uproject' -game");
        assert_eq!(again(&Ask { command: Some("blender".into()), cwd: None, ..ask(1.0, 0.0) }), "To start it again (it waits for room): relay turn --memory 1 --for 'the editor' -- blender");
    }

    #[test]
    fn what_a_running_program_will_still_take_is_counted() {
        // 20 GB are free, but the one that just started holds 2 of its 10: 12 are left, 1.5 kept.
        let started = [running(1, ask(10.0, 5.0), (2.0, 1.0))];
        assert_eq!(pick(&[turn(2, ask(11.0, 5.0), Duration::ZERO)], &started, &ROOM).0, None);
        assert_eq!(pick(&[turn(2, ask(10.0, 5.0), Duration::ZERO)], &started, &ROOM).0, Some(2));
        // Grown to its size, it is in the free figure already.
        let grown = [running(1, ask(10.0, 5.0), (10.0, 5.0))];
        assert_eq!(pick(&[turn(2, ask(11.0, 5.0), Duration::ZERO)], &grown, &ROOM).0, Some(2));
        let (_, why) = pick(&[turn(2, ask(1.0, 8.0), Duration::ZERO)], &started, &ROOM);
        assert_eq!(why, ["needs 8.0 GB of graphics memory and 7.0 GB is to spare. Held by: s1's the editor (turn 1): 1.0 GB now, 4.0 GB more to come"]);
    }

    /// The reason names what holds the memory, biggest first, with sizes and when it lets go.
    #[test]
    fn a_hold_says_what_holds_the_memory() {
        let room = Room { memory: 6.0 * GB, ..ROOM };
        let film = running(1, Ask { what: "the film".into(), ..ask(9.0, 0.0) }, (7.0, 0.0));
        let model = Holder { what: "the model of this PC Qwen3.5 9B".into(), memory: 6.5 * GB, gpu: 6.0 * GB, until: Some("unloaded after 15 minutes unused".into()) };
        let small = Holder { what: "calm-otter's programs".into(), memory: 100.0, gpu: 0.0, until: None };
        let waiting: Vec<Turn> = vec![turn(2, ask(8.0, 0.0), Duration::ZERO)];
        let (chosen, why) = next(&waiting.iter().collect::<Vec<_>>(), &[&film], &room, &[model, small], false, Instant::now());
        assert_eq!(chosen, None);
        assert_eq!(why, ["needs 8.0 GB of memory and 2.5 GB is to spare. Held by: s1's the film (turn 1): 7.0 GB now, 2.0 GB more to come; the model of this PC Qwen3.5 9B: 6.5 GB, unloaded after 15 minutes unused"]);
        assert!(on_hold(&why[0]) && !on_hold(STARTING) && !on_hold(""));
    }

    #[test]
    fn a_request_too_big_for_now_lets_others_pass_but_not_for_ever() {
        let busy = [running(1, ask(10.0, 0.0), (10.0, 0.0))];
        let room = Room { memory: 10.0 * GB, ..ROOM };
        let line = |waited| [turn(2, ask(15.0, 0.0), waited), turn(3, ask(2.0, 0.0), Duration::ZERO)];
        assert_eq!(pick(&line(Duration::ZERO), &busy, &room).0, Some(3), "the small one passes");
        let (chosen, why) = pick(&line(AGED + Duration::from_secs(1)), &busy, &room);
        assert_eq!((chosen, why[1].as_str()), (None, "s2 has waited longest and is next"));
        assert_eq!(pick(&line(AGED + HOLDS + Duration::from_secs(1)), &busy, &room).0, Some(3), "the line is not stuck behind it");
        // One that would not fit even when they end never holds the line.
        let never = [turn(2, ask(25.0, 0.0), AGED + Duration::from_secs(1)), turn(3, ask(2.0, 0.0), Duration::ZERO)];
        assert_eq!(pick(&never, &busy, &room).0, Some(3));
    }

    #[test]
    fn kinds_have_a_limit_and_alone_means_alone() {
        let unreal = |at_once| Ask { kind: Some("unreal".into()), at_once, ..ask(1.0, 1.0) };
        let one = [running(1, unreal(Some(2)), (1.0, 1.0))];
        assert_eq!(pick(&[turn(2, unreal(Some(2)), Duration::ZERO)], &one, &ROOM).0, Some(2));
        let two = [running(1, unreal(Some(2)), (1.0, 1.0)), running(2, unreal(None), (1.0, 1.0))];
        assert_eq!(pick(&[turn(3, unreal(None), Duration::ZERO)], &two, &ROOM), (None, vec!["2 of unreal at once; running now: s1, s2".into()]));
        assert_eq!(pick(&[turn(3, ask(1.0, 1.0), Duration::ZERO)], &two, &ROOM).0, Some(3), "another kind is not counted");
        let alone = Ask { alone: true, ..ask(1.0, 1.0) };
        assert_eq!(pick(&[turn(3, alone.clone(), Duration::ZERO)], &one, &ROOM).0, None);
        assert_eq!(pick(&[turn(3, alone.clone(), Duration::ZERO)], &[], &ROOM).0, Some(3));
        assert_eq!(pick(&[turn(3, ask(1.0, 0.0), Duration::ZERO)], &[running(1, alone, (1.0, 1.0))], &ROOM).0, None);
    }

    #[test]
    fn turns_start_in_order_wait_while_playing_and_end_with_their_process() {
        let turns = Turns::default();
        let nothing = |_: &Ask, _: Option<Id>| (0.0, 0.0);
        assert_eq!(turns.ask(None, ask(40.0, 0.0), &ROOM).unwrap_err().code, "machine.too_big");
        assert_eq!(turns.ask(None, ask(1.0, 13.0), &ROOM).unwrap_err().code, "machine.too_big");
        let mut child = std::process::Command::new("sleep").arg("30").spawn().unwrap();
        let first = Ask { pid: Some(child.id()), ..ask(10.0, 4.0) };
        let (a, new) = turns.ask(Some((1, "a".into())), first.clone(), &ROOM).unwrap();
        assert!(new);
        assert_eq!(turns.ask(Some((1, "a".into())), first, &ROOM).unwrap(), (a, false), "asking again is the same turn");
        let (b, _) = turns.ask(Some((2, "b".into())), ask(10.0, 4.0), &ROOM).unwrap();

        turns.play(true);
        let (started, _, held, _) = turns.look(Some(&ROOM), &[], &nothing);
        assert!(started.is_empty());
        assert_eq!(turns.get(a).unwrap().why.unwrap(), "the person is playing a game; it starts by itself afterwards");
        // Both are on hold, and told so once.
        assert_eq!(held.iter().map(|held| (held.turn, held.first)).collect::<Vec<_>>(), [(a, true), (b, true)]);
        assert!(turns.look(Some(&ROOM), &[], &nothing).2.is_empty(), "the same reason is not told again");
        turns.play(false);
        let (started, _, held, changed) = turns.look(Some(&ROOM), &[], &nothing);
        assert_eq!((started.len(), started[0].1.turn_id, started[0].2, started[0].3, changed), (1, a, false, true, true));
        let waits = turns.get(b).unwrap();
        assert_eq!((waits.state.as_str(), waits.position, waits.why.as_deref()), ("waiting", Some(1), Some("needs 10.0 GB of memory and 8.5 GB is to spare. Held by: a's the editor (turn 1): 0.0 GB now, 10.0 GB more to come")));
        assert_eq!(held.iter().map(|held| (held.turn, held.first)).collect::<Vec<_>>(), [(b, false)], "another reason: its status line changes");
        assert_eq!(turns.play(true), [(1, "the editor".to_string())], "who runs is told");
        assert!(turns.play(true).is_empty(), "once");
        turns.play(false);

        child.kill().unwrap();
        child.wait().unwrap();
        let (started, _, _, _) = turns.look(Some(&ROOM), &[], &nothing);
        assert_eq!((started.len(), started[0].1.turn_id, started[0].2), (1, b, true), "a claim without a process wakes its session");
        assert!(turns.get(a).is_none());
        assert_eq!(turns.release(|_, session, _| session == Some(2)), 1);
        assert!(turns.is_empty());
    }
}

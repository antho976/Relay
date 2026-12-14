//! Turns on the machine: what `device_lease` is for a phone, for memory and graphics memory.
//!
//! Several sessions each start something that takes most of what is left (a game engine, a local
//! model, a render), and the second one ends them both. A session asks for a turn first, says what
//! it will need, and is told when there is room.
//!
//! Two ways to ask:
//! - `relay turn --memory 11 --gpu 5 -- command` waits, runs the command, and the turn lasts as
//!   long as the command does (its `pid` says so, however it ends);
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
//! All of it lives in memory, behind its own lock and never the store's. The agents end with the
//! engine, so there is nothing to bring back after a restart.

use crate::engine::{Engine, IntoBus};
use crate::machine::{self, Gpu, Memory};
use relay_bus::error::BusError;
use relay_bus::ops::machine::{Turn as View, TurnsOut};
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
/// Kept free whatever is asked for, as a part of the machine's memory.
const KEEP: f64 = 0.05;

/// What a running turn's program takes now, in MB: memory, graphics memory.
type Uses<'a> = dyn Fn(&Ask, Option<Id>) -> (f64, f64) + 'a;
/// A turn that just started: its session, the turn, and whether the session has to be woken for it (no
/// process of its own waits).
type Started = (Option<Id>, View, bool);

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
}

impl Turn {
    /// Memory and graphics memory it has asked for and not taken yet.
    fn to_come(&self) -> (f64, f64) {
        ((self.ask.memory - self.uses.0).max(0.0), (self.ask.gpu - self.uses.1).max(0.0))
    }
    fn who(&self) -> &str {
        self.session.as_ref().map_or("you", |(_, name)| name)
    }
    fn expires(&self) -> Option<Instant> {
        let (at, _) = self.granted.as_ref()?;
        self.ask.pid.is_none().then(|| *at + Duration::from_secs(u64::from(self.ask.minutes.unwrap_or(CLAIM_MINUTES)) * 60))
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

/// Why `ask` cannot start now, given what runs; `None` when it can.
fn blocked(ask: &Ask, running: &[&Turn], room: &Room) -> Option<String> {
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
        return Some(format!("needs {} of memory and {} is to spare", gb(ask.memory), gb(spare)));
    }
    if let Some((free, _)) = room.gpu {
        if ask.gpu > 0.0 && ask.gpu > free - gpu {
            return Some(format!("needs {} of graphics memory and {} is to spare", gb(ask.gpu), gb(free - gpu)));
        }
    }
    None
}

/// Would `ask` fit if every running turn ended and gave back what it uses?
fn fits_when_they_end(ask: &Ask, running: &[&Turn], room: &Room) -> bool {
    let (memory, gpu) = running.iter().fold((0.0, 0.0), |sum, turn| (sum.0 + turn.uses.0, sum.1 + turn.uses.1));
    blocked(ask, &[], &Room { memory: room.memory + memory, gpu: room.gpu.map(|(free, total)| (free + gpu, total)), ..*room }).is_none()
}

/// The waiting turn to start next, and why each of the others waits, in line order. `waiting` is
/// in the order they asked.
fn next(waiting: &[&Turn], running: &[&Turn], room: &Room, playing: bool, now: Instant) -> (Option<usize>, Vec<String>) {
    let mut why = Vec::with_capacity(waiting.len());
    let mut chosen = None;
    let mut held_by: Option<&str> = None;
    for (at, turn) in waiting.iter().enumerate() {
        if playing {
            why.push("you are playing; it starts by itself afterwards".into());
            continue;
        }
        if let Some(reason) = blocked(&turn.ask, running, room) {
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
            why.push("starting in a moment".into());
        }
    }
    (chosen, why)
}

#[derive(Default)]
struct State {
    turns: Vec<Turn>,
    last: Id,
    playing: bool,
}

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
    /// turn, so a caller that lost its connection may ask again.
    pub fn ask(&self, session: Option<(Id, String)>, ask: Ask, room: &Room) -> Result<Id, BusError> {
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
            return Ok(turn.id);
        }
        state.last += 1;
        let id = state.last;
        state.turns.push(Turn {
            id, session, ask, pid_started: started, asked: Instant::now(), asked_at: crate::time::now(),
            granted: None, baseline: (0.0, 0.0), uses: (0.0, 0.0), why: "starting in a moment".into(),
        });
        Ok(id)
    }

    /// Give turns back; returns how many there were.
    pub fn release(&self, which: impl Fn(Id, Option<Id>) -> bool) -> usize {
        let mut state = self.lock();
        let before = state.turns.len();
        state.turns.retain(|turn| !which(turn.id, turn.session.as_ref().map(|(id, _)| *id)));
        before - state.turns.len()
    }

    /// Running first, then the line.
    pub fn list(&self) -> TurnsOut {
        let state = self.lock();
        let mut line = 0;
        let mut turns: Vec<View> = state.turns.iter().filter(|turn| turn.granted.is_some()).map(|turn| turn.view(None)).collect();
        turns.extend(state.turns.iter().filter(|turn| turn.granted.is_none()).map(|turn| {
            line += 1;
            turn.view(Some(line))
        }));
        TurnsOut { turns, playing: state.playing }
    }

    pub fn get(&self, id: Id) -> Option<View> {
        self.list().turns.into_iter().find(|turn| turn.turn_id == id)
    }

    fn is_empty(&self) -> bool {
        self.lock().turns.is_empty()
    }

    /// Drop the turns whose process has ended or whose time is up, then start what fits. Returns
    /// the turns that just started, and whether anything changed.
    fn look(&self, room: Option<&Room>, uses: &Uses) -> (Vec<Started>, bool) {
        let mut state = self.lock();
        let now = Instant::now();
        let before = state.turns.len();
        state.turns.retain(|turn| {
            let alive = turn.ask.pid.is_none_or(|pid| started(pid).is_some_and(|at| turn.pid_started == Some(at)));
            alive && turn.expires().is_none_or(|at| at > now) && (turn.granted.is_some() || now.saturating_duration_since(turn.asked) < WAITS_AT_MOST)
        });
        let mut changed = state.turns.len() != before;
        for turn in state.turns.iter_mut().filter(|turn| turn.granted.is_some()) {
            let now = uses(&turn.ask, turn.session.as_ref().map(|(id, _)| *id));
            turn.uses = ((now.0 - turn.baseline.0).max(0.0), (now.1 - turn.baseline.1).max(0.0));
        }
        let mut started = Vec::new();
        while let Some(room) = room {
            let playing = state.playing;
            let (chosen, why) = {
                let (running, waiting): (Vec<&Turn>, Vec<&Turn>) = state.turns.iter().partition(|turn| turn.granted.is_some());
                let (chosen, why) = next(&waiting, &running, room, playing, now);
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
            started.push((turn.session.as_ref().map(|(id, _)| *id), turn.view(None), turn.ask.pid.is_none()));
            changed = true;
        }
        (started, changed)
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
fn started(pid: u32) -> Option<u64> {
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
    session.and_then(|id| engine.pty(id))
        .and_then(|pty| machine::session_usage(i64::from(pty.pid()), gpu))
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
    let (started, changed) = turns.look(room.as_ref(), &|ask, session| uses_now(engine, gpu.as_deref(), ask, session));
    for (session, turn, wake) in started {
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

pub fn announce(engine: &Engine) {
    engine.emit_system(CHANGED, serde_json::to_value(engine.turns.list()).unwrap_or_default());
}

/// Gaming mode went on or off. On: nothing new starts, and whoever runs something is told, since
/// only they can end it without losing work. Off: the line goes on by itself.
pub fn playing(engine: &Arc<Engine>, playing: bool, until: Option<&str>) {
    let running = engine.turns.play(playing);
    for (id, what) in running {
        let until = until.map(|at| format!(" until {at}")).unwrap_or_default();
        let text = format!("The person is playing a game now{until}. Please finish {what} in the next 5 minutes, save what you need and end it: the turn goes back by itself, and you can ask for another, which starts when they are done.");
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
            granted: None, baseline: (0.0, 0.0), uses: (0.0, 0.0), why: String::new(),
        }
    }
    fn running(id: Id, ask: Ask, uses: (f64, f64)) -> Turn {
        Turn { granted: Some((Instant::now(), String::new())), uses: (uses.0 * GB, uses.1 * GB), ..turn(id, ask, Duration::ZERO) }
    }
    fn pick(waiting: &[Turn], running: &[Turn], room: &Room) -> (Option<Id>, Vec<String>) {
        let waiting: Vec<&Turn> = waiting.iter().collect();
        let (chosen, why) = next(&waiting, &running.iter().collect::<Vec<_>>(), room, false, Instant::now());
        (chosen.map(|at| waiting[at].id), why)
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
        assert_eq!(why, ["needs 8.0 GB of graphics memory and 7.0 GB is to spare"]);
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
        let a = turns.ask(Some((1, "a".into())), first.clone(), &ROOM).unwrap();
        assert_eq!(turns.ask(Some((1, "a".into())), first, &ROOM).unwrap(), a, "asking again is the same turn");
        let b = turns.ask(Some((2, "b".into())), ask(10.0, 4.0), &ROOM).unwrap();

        turns.play(true);
        assert!(turns.look(Some(&ROOM), &nothing).0.is_empty());
        assert_eq!(turns.get(a).unwrap().why.unwrap(), "you are playing; it starts by itself afterwards");
        turns.play(false);
        let (started, changed) = turns.look(Some(&ROOM), &nothing);
        assert_eq!((started.len(), started[0].1.turn_id, started[0].2, changed), (1, a, false, true));
        let waits = turns.get(b).unwrap();
        assert_eq!((waits.state.as_str(), waits.position, waits.why.as_deref()), ("waiting", Some(1), Some("needs 10.0 GB of memory and 8.5 GB is to spare")));
        assert_eq!(turns.play(true), [(1, "the editor".to_string())], "who runs is told");
        assert!(turns.play(true).is_empty(), "once");
        turns.play(false);

        child.kill().unwrap();
        child.wait().unwrap();
        let (started, _) = turns.look(Some(&ROOM), &nothing);
        assert_eq!((started.len(), started[0].1.turn_id, started[0].2), (1, b, true), "a claim without a process wakes its session");
        assert!(turns.get(a).is_none());
        assert_eq!(turns.release(|_, session| session == Some(2)), 1);
        assert!(turns.is_empty());
    }
}

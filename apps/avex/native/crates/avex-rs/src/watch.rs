//! The watch, the phone's end (stage 4): what arrives from the Kotlin wear app (`In`) is handled
//! here on the store's worker, in turn with the screen's commands, and what the wrist is shown is
//! worked out from the same [`State`] the screen draws. The Java shell only carries bytes
//! (`WatchLink`, `WatchListener`): every decision is here or in relay-gym (`wire`, `watch`,
//! `avex::watch`).
//!
//! - A command (`/cmd/log-set`, `/cmd/undo-set`, `/cmd/set-rpe`, `/cmd/timer`) is carried out once
//!   per command id: the ack it was answered with is kept in the store (`wear_command`) and a resend
//!   is answered with it again, doing nothing. A wrist set is logged by the Log key's own path
//!   (`store::log`): the rest that ran ends, the set is written, the next rest starts. Each ack goes
//!   to its own path (`/cmd/ack/<id>`); the one that falls out of the newest ten is deleted.
//! - A command from a newer protocol is refused by its id alone ("Update Avex RS on your phone").
//! - Heart rate (`/hr/batch`) is stored for the open workout and acked on `/hr/ack`.
//! - The wrist's buzz ack (`/haptic/ack`) is kept ([`HapticAcks`]) and reaches the shell's decision
//!   through the state ([`crate::shell::Handoff`]).
//! - After anything that changed the store, the state is read again, the screen is sent it
//!   ([`Reply::Watched`](crate::store::Reply::Watched), with the lift the wrist logged on), or with
//!   no screen the shell is decided and handed over here; and the wrist is sent what changed.

use relay_gym::avex::{self, Avex, WatchLog};
use relay_gym::rest::RestTimer;
use relay_gym::watch::{self as rules, Desired, HapticAcks, Op, Publisher};
use relay_gym::wire::{self, CmdAck, Decoded, HapticAck, HrBatch, LogSetCommand, SetRpeCommand, TimerAction, TimerCommand, UndoSetCommand, Wire};

use crate::store::{When, Worker};
use crate::today::State;

/// What the Java shell hands in.
#[derive(Clone, Debug, PartialEq)]
pub enum In {
    /// A Data Layer message from the wrist.
    Message { path: String, data: Vec<u8> },
    /// The watch nodes with Avex on them: any paired, any in reach.
    Nodes { paired: bool, reachable: bool },
}

/// The phone end's memory between messages: what the wrist was last sent, its buzz acks, whether a
/// watch is there, and the calories it measured for the open workout.
#[derive(Default)]
pub struct Side {
    pub publisher: Publisher,
    pub acks: HapticAcks,
    pub paired: bool,
    pub reachable: bool,
    /// The open workout's id and the watch's measured calories (Kotlin kept these in memory too).
    pub kcal: Option<(i64, f64)>,
    pruned: bool,
}

/// What handling one message did.
#[derive(Debug, Default)]
pub struct Handled {
    /// Data Layer writes: the ack, and for heart rate its ack.
    pub ops: Vec<Op>,
    /// The store or the watch's part changed: read the state again, tell the screen, republish.
    pub changed: bool,
    /// The lift a wrist set went on.
    pub lift: Option<String>,
}

/// The ack for a command from a newer protocol: its id read from the raw bytes.
pub const UPDATE_PHONE: &str = "Update Avex RS on your phone";

impl Side {
    /// The watch's part written into the state's open workout, for the shell.
    pub fn stamp(&self, state: &mut State) {
        if let State::Ready { workout: Some(w), .. } = state {
            let identity = self.publisher.identity;
            w.handoff = crate::shell::Handoff {
                reachable: self.reachable,
                identity,
                acked: self.acks.timer_end_at_ms == identity && identity != 0 && (self.acks.at_ms - identity).abs() <= rules::HAPTIC_ACK_WINDOW_MS,
            };
        }
    }

    /// The writes that bring the wrist to `state`; none with no watch paired.
    pub fn publish(&mut self, state: &State, when: &When) -> Vec<Op> {
        if !self.paired {
            return Vec::new();
        }
        let d = desired(state, when);
        self.publisher.diff(&d)
    }
}

/// What the wrist should hold for `state` at `when`: the open workout's lift and set, its rest, the
/// glance Train shows, the config (pounds, Avex RS's accent, heart-rate acks understood).
pub fn desired(state: &State, when: &When) -> Desired {
    let config = wire::Config {
        accent_hex: format!("#{:02X}{:02X}{:02X}", crate::theme::accent().0[0], crate::theme::accent().0[1], crate::theme::accent().0[2]),
        accent_enabled: true,
        unit: wire::Unit::Lb,
        supports_hr_acknowledgements: true,
        ..wire::Config::default()
    };
    match state {
        State::Setup(_) => Desired { config, ..Desired::default() },
        State::Ready { train, workout } => Desired {
            session: workout.as_ref().map(|w| {
                let row = session_row(w);
                avex::session_live(&row, &w.day, &w.gear)
            }),
            timer: workout.as_ref().and_then(|w| w.timer).map(|t| avex::timer_state(&t, when.clocks())),
            config,
            glance: Some(rules::glance(&train.glance, when.now)),
        },
    }
}

/// The open workout as a session row, for the mirror (its id, start and day are all it reads).
fn session_row(w: &crate::today::Workout) -> avex::SessionRow {
    avex::SessionRow {
        id: w.session, uid: String::new(), day_key: w.day.day.day_key.clone(), started_at: w.started_at, finished_at: None,
        active_seconds: 0, total_volume_lb: 0.0, pr_count: 0, set_count: 0, session_type: String::new(), intensity: String::new(),
        is_untracked: false, journal: String::new(),
    }
}

/// The shell for `state` with no screen to decide it: the open workout, the lift its draft shows,
/// the rest the store holds.
pub fn shell_of(state: &State, when: &When) -> crate::shell::Shell {
    let facts = match state {
        State::Ready { workout: Some(w), .. } => Some(crate::shell::facts(w, w.day.open_lift.as_deref(), w.timer)),
        _ => None,
    };
    crate::shell::decide(facts.as_ref(), when.clocks())
}

/// Hands the writes to the platform.
pub fn carry(out: &dyn crate::store::Out, ops: &[Op]) {
    for op in ops {
        match op {
            Op::Put(path, data) => out.put(path, data),
            Op::Delete(path) => out.delete(path),
        }
    }
}

fn refusal(id: &str, kind: &str, reason: &str, now: i64) -> CmdAck {
    CmdAck { reason: Some(reason.into()), kind: kind.into(), ..CmdAck::new(id, false, now) }
}

/// A command run once per id: the kept ack answers a resend; else `effect` runs, its ack is kept,
/// and the ack that falls out of the newest ten on the Data Layer is deleted. A store failure
/// answers nothing and keeps nothing, so the wrist's resend runs it again.
fn once(a: &mut Avex, side: &mut Side, id: &str, when: &When, h: &mut Handled, effect: impl FnOnce(&mut Avex) -> Result<CmdAck, String>) {
    match a.watch_ack(id) {
        Ok(Some(ack)) => {
            h.ops.push(Op::Put(wire::ack_path(id), ack.encode()));
            return;
        }
        Ok(None) => {}
        Err(e) => {
            eprintln!("avex-rs: the watch's ledger: {e}");
            return;
        }
    }
    let ack = match effect(a) {
        Ok(ack) => ack,
        Err(e) => {
            eprintln!("avex-rs: a watch command failed: {e}");
            return;
        }
    };
    if let Err(e) = a.record_watch_ack(&ack, when.now) {
        eprintln!("avex-rs: the watch's ledger: {e}");
    }
    if !std::mem::replace(&mut side.pruned, true) {
        let _ = a.prune_watch_acks(when.now);
    }
    h.ops.push(Op::Put(wire::ack_path(id), ack.encode()));
    if let Ok(Some(gone)) = a.watch_ack_beyond(rules::ACK_HISTORY) {
        h.ops.push(Op::Delete(wire::ack_path(&gone)));
    }
    h.changed = true;
}

/// Decodes a command; a newer protocol's is refused by its id, a corrupt one dropped.
fn command<T: Wire>(data: &[u8], kind: &str, now: i64, h: &mut Handled) -> Option<T> {
    match wire::decode::<T>(data) {
        Decoded::Ok(c) => Some(c),
        Decoded::NewerVersion => {
            if let Some(id) = wire::probe_command_id(data) {
                h.ops.push(Op::Put(wire::ack_path(&id), refusal(&id, kind, UPDATE_PHONE, now).encode()));
            }
            None
        }
        Decoded::Invalid => None,
    }
}

/// Handles one thing from the watch.
pub(crate) fn handle(a: &mut Avex, wk: &mut Worker, side: &mut Side, input: &In, when: &When) -> Handled {
    let mut h = Handled::default();
    let now = when.now;
    let (path, data) = match input {
        In::Nodes { paired, reachable } => {
            if *paired && !side.paired {
                side.publisher.forget();
            }
            h.changed = side.paired != *paired || side.reachable != *reachable;
            side.paired = *paired;
            side.reachable = *reachable;
            return h;
        }
        In::Message { path, data } => (path.as_str(), data.as_slice()),
    };
    match path {
        wire::PATH_CMD_LOG_SET => {
            let Some(c) = command::<LogSetCommand>(data, CmdAck::KIND_LOG_SET, now, &mut h) else { return h };
            let mut lift = None;
            once(a, side, &c.command_id, when, &mut h, |a| {
                let refuse = |r: &str| Ok(refusal(&c.command_id, CmdAck::KIND_LOG_SET, r, now));
                match a.plan_watch_log(&c, now).map_err(|e| e.to_string())? {
                    WatchLog::Refuse(r) => refuse(&r),
                    WatchLog::Confirm => Ok(CmdAck { reason: Some("big jump".into()), needs_confirm: true, kind: CmdAck::KIND_LOG_SET.into(), ..CmdAck::new(&c.command_id, false, now) }),
                    WatchLog::Log(set) => match crate::store::log(a, wk, &set, when) {
                        Ok(l) => {
                            let _ = a.set_open_lift(set.session, Some(&set.exercise_id), now);
                            lift = Some(set.exercise_id.clone());
                            Ok(CmdAck { pr: l.is_pr, set_id: Some(l.set_id), kind: CmdAck::KIND_LOG_SET.into(), ..CmdAck::new(&c.command_id, true, now) })
                        }
                        // The store's own words, without the screen's tail.
                        Err(m) => refuse(m.split(". The set was not logged").next().unwrap_or(&m)),
                    },
                }
            });
            h.lift = lift;
        }
        wire::PATH_CMD_UNDO_SET => {
            let Some(c) = command::<UndoSetCommand>(data, CmdAck::KIND_UNDO_SET, now, &mut h) else { return h };
            once(a, side, &c.command_id, when, &mut h, |a| a.watch_undo(&c, now).map_err(|e| e.to_string()));
        }
        wire::PATH_CMD_SET_RPE => {
            let Some(c) = command::<SetRpeCommand>(data, CmdAck::KIND_SET_RPE, now, &mut h) else { return h };
            once(a, side, &c.command_id, when, &mut h, |a| a.watch_rpe(&c, now).map_err(|e| e.to_string()));
        }
        wire::PATH_CMD_TIMER => {
            let Some(c) = command::<TimerCommand>(data, CmdAck::KIND_TIMER, now, &mut h) else { return h };
            once(a, side, &c.command_id, when, &mut h, |a| {
                timer(a, wk, c.action, when)?;
                Ok(CmdAck { kind: CmdAck::KIND_TIMER.into(), ..CmdAck::new(&c.command_id, true, now) })
            });
        }
        wire::PATH_HR_BATCH => {
            let Decoded::Ok(b) = wire::decode::<HrBatch>(data) else { return h };
            match a.ingest_hr(&b, now) {
                Ok(got) => {
                    if let Some(k) = got.kcal {
                        side.kcal = Some((b.session_id, k));
                    }
                    if let Some(ack) = got.ack {
                        h.ops.push(Op::Put(wire::PATH_HR_ACK.into(), ack.encode()));
                    }
                }
                // Not acked: the wrist keeps the batch and sends it again.
                Err(e) => eprintln!("avex-rs: heart rate not stored: {e}"),
            }
        }
        wire::PATH_HAPTIC_ACK => {
            if let Decoded::Ok(ack) = wire::decode::<HapticAck>(data) {
                side.acks.record(ack.timer_end_at_ms, now);
                h.changed = true;
            }
        }
        _ => {}
    }
    h
}

/// The wrist's rest controls on the store's rest, as the screen's own: Skip ends it (a skipped
/// rest), +30 adds to it (counted in the rest's `seconds_added`), Start starts the rest for the
/// last lift logged. With no open workout, or no rest to change, nothing is done.
fn timer(a: &mut Avex, wk: &mut Worker, action: TimerAction, when: &When) -> Result<(), String> {
    let e = |e: avex::AvexError| e.to_string();
    let Some(w) = a.active_workout().map_err(e)? else { return Ok(()) };
    let s = w.session.id;
    let t = a.rest_timer_now(s, when.clocks()).map_err(e)?;
    match (action, t) {
        (TimerAction::Skip, Some(t)) => {
            crate::store::end_rest(a, wk, s, &t, avex::RestEnd::Skipped, when.now, when.clocks())?;
            a.save_rest_timer(s, None, when.clocks(), when.now).map_err(e)
        }
        (TimerAction::Add30, Some(t)) => {
            wk.added += 30;
            a.save_rest_timer(s, Some(&t.add_seconds(when.boot, 30)), when.clocks(), when.now).map_err(e)
        }
        (TimerAction::Start, _) => {
            let last = w.exercises.iter().flat_map(|x| x.sets.iter().map(move |st| (st.completed_at, x.exercise_id.clone()))).max_by_key(|x| x.0);
            let Some((_, ex)) = last else { return Ok(()) };
            let secs = a.rest_for_next_set(s, &ex).map_err(e)?.seconds;
            wk.added = 0;
            a.save_rest_timer(s, Some(&RestTimer::start(when.boot, secs)), when.clocks(), when.now).map_err(e)
        }
        _ => Ok(()),
    }
}

#[cfg(test)]
mod tests;

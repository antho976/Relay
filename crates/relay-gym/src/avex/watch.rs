//! The phone end of the watch, its store side (Avex RS stage 4): what the wrist is shown of the
//! open workout (Kotlin `WatchSessionMirror`), what a wrist command does to the store
//! (`SetLogUseCase.logFromWatch`, `undoLastFromWatch`, `rpeFromWatch`), the command ledger
//! (`WearCommandLedger`, migration 6) and the heart rate coming in (`WearHrIngest`). The pure rules
//! are `crate::watch`; the wire is `crate::wire`. The app's worker strings them together: a set
//! logged from the wrist is written by the same path the phone's Log key takes.
//!
//! Units: Avex RS is in pounds, so the wrist is sent pounds; a stack lift is sent as a plate count
//! (`isPlates`), a bodyweight lift with no weight. The ± step is the owner's: one plate on the
//! stack, the gap between owned dumbbells on a dumbbell lift (RS_SPEC section 7).

use super::plan::{DayView, SlotView};
use super::read::SessionRow;
use super::write::{low_reps, Load, LogSet};
use super::{Avex, Result};
use crate::e1rm::LiftSet;
use crate::gear::Gear;
use crate::library::ExerciseUnit;
use crate::rest::{Clocks, RestTimer};
use crate::units::trim_decimal;
use crate::watch::{self as rules, resolve_slot};
use crate::wire::{self, CmdAck, HrBatch, HrBatchAck, LogSetCommand, SessionLive, SetRpeCommand, TimerState, UndoSetCommand, Unit, Wire};
use rusqlite::{params, OptionalExtension};

/// Sets logged on a slot today, warm-ups included (what the set table and the shell count).
fn done(s: &SlotView) -> u32 {
    s.logged.as_ref().map_or(0, |l| l.sets.len() as u32)
}

/// Whether the wrist may land on a slot: not skipped and not declared done.
fn open(s: &SlotView) -> bool {
    !s.skipped && !s.finished_early
}

/// Which slot the wrist is on: the lift the phone's screen shows while it has sets to go (the
/// wrist follows the screen); else Kotlin's rule (`resolve_slot`): the last lift logged while short
/// of its plan, else the next one with sets to go after it, passing skipped and finished lifts. A
/// skipped slot reads as full, so a started-then-skipped lift does not hold the wrist. `None` with
/// no slots.
pub fn current_lift(day: &DayView) -> Option<usize> {
    let slots = &day.slots;
    let shown = day.open_lift.as_deref().and_then(|id| slots.iter().position(|s| s.exercise_id == id));
    if let Some(i) = shown.filter(|&i| open(&slots[i]) && done(&slots[i]) < slots[i].sets) {
        return Some(i);
    }
    let planned: Vec<u32> = slots.iter().map(|s| s.sets).collect();
    let counts: Vec<u32> = slots.iter().map(|s| if s.skipped { done(s).max(s.sets) } else { done(s) }).collect();
    let last = slots.iter().enumerate()
        .filter_map(|(i, s)| s.logged.as_ref().and_then(|l| l.sets.iter().map(|x| x.completed_at).max()).map(|t| (t, i)))
        .max().map(|(_, i)| i);
    let early: Vec<usize> = slots.iter().enumerate().filter(|(_, s)| !open(s)).map(|(i, _)| i).collect();
    let i = resolve_slot(&planned, &counts, last, &early);
    (i >= 0).then_some(i as usize)
}

/// The ± step on the wrist for a lift: one plate on the stack; on a dumbbell lift the smallest gap
/// between owned dumbbells (10 for 10s and 20s), so the bezel moves from one pair to the next.
fn step(unit: ExerciseUnit, gear: &Gear) -> f64 {
    match unit {
        ExerciseUnit::Plates => 1.0,
        ExerciseUnit::Dumbbell => {
            let d = gear.dumbbells();
            d.windows(2).map(|w| w[1] - w[0]).filter(|g| *g > 0.0).fold(None, |m: Option<f64>, g| Some(m.map_or(g, |m| m.min(g)))).unwrap_or(5.0)
        }
        _ => 5.0,
    }
}

/// The weight text the wrist starts from: pounds, or a plate count on the stack, or none.
fn weight_text(load: Option<Load>) -> Option<String> {
    match load? {
        Load::Lb(lb) => Some(trim_decimal(lb)),
        Load::Plates(n) => Some(trim_decimal(n)),
        Load::Bodyweight => None,
    }
}

/// `/session/live` for the open workout `session` on `day` (its `day_with_targets`): the current
/// lift, its next set and the coach's target for it, the sets done, whether the last set of the
/// workout was a record.
pub fn session_live(session: &SessionRow, day: &DayView, gear: &Gear) -> SessionLive {
    let mut s = SessionLive::new(session.id, &day.day.name, session.started_at);
    s.exercise_count = day.slots.len() as i32;
    let last_pr = day.slots.iter().filter_map(|x| x.logged.as_ref()).flat_map(|l| l.sets.iter())
        .max_by_key(|x| (x.completed_at, x.id)).is_some_and(|x| x.is_pr);
    s.last_set_was_pr = last_pr;
    let Some(i) = current_lift(day) else { return s };
    let slot = &day.slots[i];
    let n = done(slot);
    let target = slot.targets.get(n as usize).or(slot.targets.last());
    s.exercise_id = Some(slot.exercise_id.clone());
    s.exercise_name = Some(slot.name.clone());
    s.exercise_index = i as i32 + 1;
    s.set_index = (n + 1).min(slot.sets) as i32;
    s.set_total = slot.sets as i32;
    s.logged_sets = n as i32;
    s.is_plates = slot.unit == ExerciseUnit::Plates;
    s.is_bodyweight = slot.unit == ExerciseUnit::Bodyweight;
    s.target_weight_text = if s.is_bodyweight { None } else { weight_text(target.and_then(|t| t.load)) };
    s.target_reps_text = Some(target.and_then(|t| t.reps).map_or_else(|| slot.reps.clone(), |r| r.to_string()));
    s.unit = Unit::Lb;
    s.weight_step = step(slot.unit, gear);
    s
}

/// `/timer/state` for the rest `t` at `at`: the end on the wall clock and the moment published. A
/// rest that has run out is sent paused at zero, as Kotlin's controller held it.
pub fn timer_state(t: &RestTimer, at: Clocks) -> TimerState {
    let p = t.payload(at.boot_ms, at.wall_ms);
    if !t.is_paused() && t.is_finished(at.boot_ms) {
        return TimerState { v: wire::VERSION, end_at_ms: 0, total_seconds: p.total_seconds, paused: true, paused_remaining_seconds: 0, published_at_ms: at.wall_ms };
    }
    TimerState {
        v: wire::VERSION, end_at_ms: if p.paused { 0 } else { p.end_at_ms }, total_seconds: p.total_seconds, paused: p.paused,
        paused_remaining_seconds: p.paused_remaining_seconds, published_at_ms: p.published_at_ms,
    }
}

/// The wrist's weight text as a load for a lift of `unit`: a plate count on the stack, pounds
/// otherwise. Its first number is read ("20", "3", "187.5 lb"); `None` when there is none.
pub fn wrist_load(text: &str, unit: ExerciseUnit) -> Option<Load> {
    let t = text.trim();
    let num: String = t.chars().take_while(|c| c.is_ascii_digit() || *c == '.').collect();
    let v: f64 = num.parse().ok().filter(|v: &f64| v.is_finite())?;
    Some(match unit {
        ExerciseUnit::Plates => Load::Plates(v),
        ExerciseUnit::Bodyweight => Load::Bodyweight,
        _ => Load::Lb(v),
    })
}

/// RS_SPEC 3.2's big-jump rule, rewritten for the owner's gear: a set asks for a confirm tap when
/// it is two plates or more above the heaviest stack set ever logged on the lift, or when its reps
/// are far outside anything logged on it (more than double the most, and ten more than it; with no
/// history, over 30). A dumbbell's weight never asks: every move from 10 to 20 lb would trip the old
/// 50% rule. `history` is every set of the lift (warm-ups and holds are left out by the caller).
pub fn big_jump(load: Load, reps: i32, history: &[LiftSet], plate_lb: f64) -> bool {
    let working: Vec<&LiftSet> = history.iter().filter(|s| s.duration_seconds.is_none()).collect();
    let best = working.iter().filter_map(|s| s.weight_lb).fold(None, |m: Option<f64>, w| Some(m.map_or(w, |m| m.max(w))));
    if let (Load::Plates(n), Some(best)) = (load, best) {
        if plate_lb > 0.0 && n - best / plate_lb >= 2.0 - 1e-9 {
            return true;
        }
    }
    match working.iter().map(|s| s.reps).max() {
        Some(most) => reps > (2 * most).max(most + 10),
        None => reps > 30,
    }
}

/// What a wrist set comes to.
#[derive(Clone, Debug, PartialEq)]
pub enum WatchLog {
    /// Log it, with the phone's own Log path.
    Log(Box<LogSet>),
    /// Refused, for the wrist's quiet line.
    Refuse(String),
    /// A big jump: answer `needsConfirm`, log nothing.
    Confirm,
}

/// What a heart-rate batch did.
#[derive(Clone, Debug, PartialEq)]
pub struct HrIngest {
    /// The ack to publish: a batch with an id is acked once stored or dropped for good; `None`
    /// for a batch too big to take (the wrist resends it in smaller pieces) or one with no id.
    pub ack: Option<HrBatchAck>,
    /// Samples newly stored.
    pub added: usize,
    /// The watch's measured calories so far, for the open workout.
    pub kcal: Option<f64>,
}

fn refuse(m: &str) -> Result<WatchLog> {
    Ok(WatchLog::Refuse(m.into()))
}

impl Avex {
    /// `logFromWatch`'s decision: the open workout, the lift the wrist was shown, the weight and
    /// reps it sent (or the coach's target), the big-jump confirm. Writes nothing; a
    /// [`WatchLog::Log`] carries the command id as the set's uid, so a resend logs nothing twice.
    pub fn plan_watch_log(&self, cmd: &LogSetCommand, now: i64) -> Result<WatchLog> {
        let Some(w) = self.active_workout()? else { return refuse("no active session") };
        if w.session.id != cmd.session_id {
            return refuse("session changed");
        }
        let Some(day) = self.day_with_targets(&w.session.day_key)? else { return refuse("no plan") };
        let Some(i) = current_lift(&day) else { return refuse("no plan") };
        let slot = &day.slots[i];
        if cmd.exercise_id.as_deref().is_some_and(|e| e != slot.exercise_id) {
            return refuse("exercise moved on");
        }
        if slot.skipped {
            return refuse("exercise skipped on the phone");
        }
        if slot.timed {
            return refuse("log timed holds on the phone");
        }
        let n = done(slot) as usize;
        let target = slot.targets.get(n).or(slot.targets.last());
        let load = match (&cmd.weight_text, slot.unit) {
            (_, ExerciseUnit::Bodyweight) => Load::Bodyweight,
            (Some(t), unit) => match wrist_load(t, unit) {
                Some(l) => l,
                None => return refuse("no target yet, pick a weight"),
            },
            (None, _) => match target.and_then(|t| t.load) {
                Some(l) => l,
                None => return refuse("no target yet, pick a weight"),
            },
        };
        let Some(reps) = cmd.reps.or_else(|| target.and_then(|t| t.reps)).or_else(|| low_reps(&slot.reps)) else {
            return refuse("no rep target, pick reps");
        };
        if reps <= 0 {
            return refuse("reps must be at least 1");
        }
        if !cmd.confirmed_jump {
            let history: Vec<LiftSet> = self.lift_sets(&slot.exercise_id)?.into_iter().map(|(_, s)| s).collect();
            if big_jump(load, reps, &history, self.gear()?.plate_lb) {
                return Ok(WatchLog::Confirm);
            }
        }
        Ok(WatchLog::Log(Box::new(LogSet {
            session: w.session.id, exercise_id: slot.exercise_id.clone(), slot_key: slot.slot_key.clone(), uid: Some(cmd.command_id.clone()),
            load, reps, rpe: None, to_failure: false, duration_seconds: None, assisted: false, warmup: false, completed_at: now,
        })))
    }

    /// `undoLastFromWatch`: the set the wrist named (its log ack's id), in the open workout, within
    /// [`rules::UNDO_WINDOW_MS`]; an older wrist naming none undoes the workout's latest set.
    pub fn watch_undo(&mut self, cmd: &UndoSetCommand, now: i64) -> Result<CmdAck> {
        let ack = |ok: bool, why: Option<&str>| CmdAck { reason: why.map(String::from), kind: CmdAck::KIND_UNDO_SET.into(), ..CmdAck::new(&cmd.command_id, ok, now) };
        let Some(w) = self.active_workout()? else { return Ok(ack(false, Some("no active session"))) };
        if w.session.id != cmd.session_id {
            return Ok(ack(false, Some("session changed")));
        }
        let sets: Vec<_> = w.exercises.iter().flat_map(|e| e.sets.iter()).collect();
        let target = match cmd.set_id {
            Some(id) => match sets.iter().find(|s| s.id == id) {
                Some(s) => *s,
                None => return Ok(ack(false, Some("already undone"))),
            },
            None => match sets.iter().max_by_key(|s| (s.completed_at, s.id)) {
                Some(s) => *s,
                None => return Ok(ack(false, Some("nothing to undo"))),
            },
        };
        if now - target.completed_at > rules::UNDO_WINDOW_MS {
            return Ok(ack(false, Some("too late to undo here, use the phone")));
        }
        self.delete_set(target.id, now)?;
        Ok(ack(true, None))
    }

    /// `rpeFromWatch`: the rating on exactly the set the log ack named, within
    /// [`rules::RPE_WINDOW_MS`] (after the finish too).
    pub fn watch_rpe(&mut self, cmd: &SetRpeCommand, now: i64) -> Result<CmdAck> {
        let ack = |ok: bool, why: Option<&str>, set: Option<i64>| CmdAck {
            reason: why.map(String::from), set_id: set, kind: CmdAck::KIND_SET_RPE.into(), ..CmdAck::new(&cmd.command_id, ok, now)
        };
        if !(6.0..=10.0).contains(&cmd.rpe) || (cmd.rpe * 2.0).fract() != 0.0 {
            return Ok(ack(false, Some("rpe out of range"), None));
        }
        let done: Option<i64> = self.conn.prepare_cached(
            "SELECT ls.completed_at FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id JOIN session s ON s.id = le.session_id
             WHERE ls.id = ?1 AND ls.deleted = 0 AND le.deleted = 0 AND s.deleted = 0",
        )?.query_row([cmd.set_id], |r| r.get(0)).optional()?;
        let Some(at) = done else { return Ok(ack(false, Some("set gone"), None)) };
        if now - at > rules::RPE_WINDOW_MS {
            return Ok(ack(false, Some("too late to rate here, use the phone"), None));
        }
        self.set_rpe(cmd.set_id, Some(cmd.rpe), now)?;
        Ok(ack(true, None, Some(cmd.set_id)))
    }

    /// The ack a command was answered with, when it was carried out before (`WearCommandLedger`).
    pub fn watch_ack(&self, command_id: &str) -> Result<Option<CmdAck>> {
        let json: Option<String> = self.conn.prepare_cached("SELECT ack_json FROM wear_command WHERE command_id = ?1")?
            .query_row([command_id], |r| r.get(0)).optional()?;
        Ok(json.and_then(|j| wire::decode::<CmdAck>(j.as_bytes()).ok()))
    }

    /// Keeps a carried-out command's ack; false when the id was already there (the first stays).
    pub fn record_watch_ack(&mut self, ack: &CmdAck, now: i64) -> Result<bool> {
        let n = self.conn.prepare_cached("INSERT OR IGNORE INTO wear_command (command_id, ack_json, at_ms) VALUES (?1, ?2, ?3)")?
            .execute(params![ack.command_id, ack.to_json(), now])?;
        Ok(n == 1)
    }

    /// The command whose ack has just fallen out of the newest `keep` (ranked by when it was kept,
    /// newest first): its Data Layer item can go. One per new ack, so the items stay bounded across
    /// process lives (Kotlin read the Data Layer back for this).
    pub fn watch_ack_beyond(&self, keep: usize) -> Result<Option<String>> {
        Ok(self.conn.prepare_cached("SELECT command_id FROM wear_command ORDER BY at_ms DESC, rowid DESC LIMIT 1 OFFSET ?1")?
            .query_row([keep as i64], |r| r.get(0)).optional()?)
    }

    /// Drops acks older than [`rules::LEDGER_RETENTION_MS`].
    pub fn prune_watch_acks(&mut self, now: i64) -> Result<usize> {
        Ok(self.conn.prepare_cached("DELETE FROM wear_command WHERE at_ms < ?1")?.execute([now - rules::LEDGER_RETENTION_MS])?)
    }

    /// `WearHrIngest.handleBatch`: samples for the open workout only, within 25 to 240 bpm, not
    /// before its start (on the watch's clock when the batch says what it is, else with a minute's
    /// slack), at most [`rules::HR_MAX_SAMPLES_PER_SESSION`]; a sample already stored (the same
    /// instant) is not stored again, so a resent batch adds nothing. One transaction.
    pub fn ingest_hr(&mut self, b: &HrBatch, now: i64) -> Result<HrIngest> {
        if b.samples.len() > wire::HR_MAX_RECEIVE_BATCH_SIZE {
            return Ok(HrIngest { ack: None, added: 0, kcal: None });
        }
        let ack = b.batch_id.as_ref().map(|id| HrBatchAck { v: wire::VERSION, session_id: b.session_id, batch_id: id.clone() });
        let nothing = HrIngest { ack: ack.clone(), added: 0, kcal: None };
        let open: Option<(i64, String, i64)> = self.conn.prepare_cached(
            "SELECT id, uid, started_at FROM session WHERE finished_at IS NULL AND deleted = 0 ORDER BY started_at DESC, id DESC LIMIT 1",
        )?.query_row([], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?))).optional()?;
        let Some((id, uid, started)) = open.filter(|o| o.0 == b.session_id) else { return Ok(nothing) };
        let tx = self.conn.transaction()?;
        let have: i64 = tx.prepare_cached("SELECT COUNT(*) FROM hr_sample WHERE session_id = ?1 AND deleted = 0")?.query_row([id], |r| r.get(0))?;
        let mut room = (rules::HR_MAX_SAMPLES_PER_SESSION - have).max(0);
        let skew = if b.sent_at_ms > 0 { b.sent_at_ms - now } else { 0 };
        let floor = started + skew - rules::HR_CLOCK_SKEW_TOLERANCE_MS;
        let mut added = 0;
        for s in &b.samples {
            if room == 0 {
                break;
            }
            if !(rules::HR_MIN_BPM..=rules::HR_MAX_BPM).contains(&s.bpm) || s.at_ms < floor {
                continue;
            }
            let n = tx.prepare_cached("INSERT OR IGNORE INTO hr_sample (uid, session_id, at_ms, bpm, updated_at) VALUES (?1, ?2, ?3, ?4, ?5)")?
                .execute(params![format!("hr:{uid}:{}", s.at_ms), id, s.at_ms, s.bpm, now])?;
            if n == 1 {
                added += 1;
                room -= 1;
            }
        }
        tx.commit()?;
        let kcal = b.total_kcal.filter(|k| k.is_finite() && *k > 0.0);
        Ok(HrIngest { ack, added, kcal })
    }
}

#[cfg(test)]
mod tests;

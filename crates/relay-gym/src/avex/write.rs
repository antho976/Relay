//! The store's stage 1 writes (RS_STORE.md section 6). Each is one transaction; an insert stamps
//! `updated_at` with the caller's `now`, an update stamps relay-money's way (never backwards,
//! saturating). Record flags and finished sessions' totals are recomputed inside the same
//! transaction (`records.rs`).

use super::read::params_json;
use super::records::{recompute_lift, refresh_totals, stamp, totals_of};
use super::{invalid, new_uid, Avex, AvexError, Result, SessionId};
use crate::gear::Gear;
use crate::generator::{GenerationParams, Preferences};
use crate::library::{self, ExerciseUnit};
use crate::program::GeneratedDay;
use crate::units::{format_plate_count, trim_decimal};
use rusqlite::{params, Connection, OptionalExtension};

/// A set's load as the person gave it.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Load {
    /// Pounds: one dumbbell on a dumbbell lift; on a stack lift it must be whole plates.
    Lb(f64),
    /// A plate count on a stack lift; stored as the count and as its pounds.
    Plates(f64),
    Bodyweight,
}

#[derive(Debug, Clone, PartialEq)]
pub struct LogSet {
    pub session: SessionId,
    /// A library id.
    pub exercise_id: String,
    /// The plan slot it fills, when it fills one.
    pub slot_key: Option<String>,
    /// The watch's set id: a resend with the same one logs nothing.
    pub uid: Option<String>,
    pub load: Load,
    pub reps: i32,
    pub rpe: Option<f64>,
    pub to_failure: bool,
    /// A timed hold: `reps` is then its seconds too, as Kotlin stores holds.
    pub duration_seconds: Option<i32>,
    /// Bands or a spotter took part of the load.
    pub assisted: bool,
    pub warmup: bool,
    /// When it was done, ms; also the write's stamp.
    pub completed_at: i64,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Logged {
    pub set_id: i64,
    pub is_pr: bool,
}

/// What [`Avex::edit_set`] changes; `None` leaves a field as it is.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct SetEdit {
    pub load: Option<Load>,
    pub reps: Option<i32>,
    pub rpe: Option<Option<f64>>,
    pub to_failure: Option<bool>,
    pub duration_seconds: Option<Option<i32>>,
    pub assisted: Option<bool>,
    pub warmup: Option<bool>,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct FinishSummary {
    pub session: SessionId,
    pub total_volume_lb: f64,
    pub set_count: i64,
    pub pr_count: i64,
    pub active_seconds: i64,
}

/// A load in the store's columns: the notation, total pounds, plate count.
struct Stored {
    text: String,
    lb: Option<f64>,
    plates: Option<f64>,
}

fn not_owned(m: String) -> AvexError { AvexError::NotOwned(m) }

/// Checks a load against the lift's unit and the owner's gear. A dumbbell load is one dumbbell
/// (review decision 2) and must be a pair the owner has; a stack load must be whole plates within
/// the stack. Bodyweight goes on any lift.
fn resolve(gear: &Gear, unit: ExerciseUnit, load: Load) -> Result<Stored> {
    let plates = |n: f64| -> Result<Stored> {
        let lb = n * gear.plate_lb;
        if !gear.is_available(ExerciseUnit::Plates, lb) {
            return Err(not_owned(format!("The stack has no load of {} plates", format_plate_count(n))));
        }
        let n = n.round();
        Ok(Stored { text: format!("{} plates", format_plate_count(n)), lb: Some(n * gear.plate_lb), plates: Some(n) })
    };
    match (load, unit) {
        (Load::Bodyweight, _) => Ok(Stored { text: "BW".into(), lb: None, plates: None }),
        (Load::Lb(lb) | Load::Plates(lb), _) if !lb.is_finite() || lb <= 0.0 => invalid("A load must be above zero"),
        (Load::Lb(lb), ExerciseUnit::Dumbbell) => {
            if !gear.is_available(ExerciseUnit::Dumbbell, lb) {
                return Err(not_owned(format!("You have no {} lb dumbbells", trim_decimal(lb))));
            }
            Ok(Stored { text: trim_decimal(lb), lb: Some(lb), plates: None })
        }
        (Load::Lb(lb), ExerciseUnit::Plates) => plates(lb / gear.plate_lb),
        (Load::Plates(n), ExerciseUnit::Plates) => plates(n),
        (Load::Lb(lb), ExerciseUnit::Weight) => Ok(Stored { text: trim_decimal(lb), lb: Some(lb), plates: None }),
        (Load::Plates(_), _) => invalid("Only a stack lift takes plates"),
        (Load::Lb(_), _) => invalid("A bodyweight lift takes no load"),
    }
}

/// The session, when it is a live workout still in progress.
pub(crate) fn open_session(conn: &Connection, s: SessionId) -> Result<()> {
    let state: Option<(Option<i64>, bool)> = conn.prepare_cached("SELECT finished_at, deleted FROM session WHERE id = ?1")?
        .query_row([s], |r| Ok((r.get(0)?, r.get(1)?))).optional()?;
    match state {
        None | Some((_, true)) => Err(AvexError::NotFound(format!("No workout {s}"))),
        Some((Some(_), false)) => invalid("That workout is finished"),
        Some((None, false)) => Ok(()),
    }
}

/// The lowest rep count a slot's rep text asks for ("8-12" → 8, "10/leg" → 10); `None` for text
/// that is not a count ("AMRAP", a hold in seconds).
pub(crate) fn low_reps(reps: &str) -> Option<i32> {
    if reps.trim_end().ends_with('s') && !reps.contains('/') { return None; }
    let digits: String = reps.trim().chars().take_while(char::is_ascii_digit).collect();
    digits.parse().ok()
}

impl Avex {
    /// Stores a generated program and makes it the active one; the old one stays, inactive.
    /// Slot keys are Kotlin's `"<day key>-<position>"`, what a logged exercise's `slot_key` names.
    pub fn save_program(&mut self, params: &GenerationParams, prefs: &Preferences, seed: i64, days: &[GeneratedDay], now: i64) -> Result<i64> {
        let tx = self.conn.transaction()?;
        tx.prepare_cached(&format!("UPDATE program SET active = 0, {} WHERE active = 1", stamp("?1")))?.execute([now])?;
        tx.prepare_cached(
            "INSERT INTO program (uid, created_at, seed, days_per_week, goal, experience, emphasis, session_minutes, deload, params, active, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, 1, ?2)",
        )?.execute(params![
            new_uid(), now, seed, params.days_per_week, params.goal, params.experience, params.emphasis, params.session_minutes,
            params.deload, params_json(params, prefs).to_string(),
        ])?;
        let program = tx.last_insert_rowid();
        for (i, d) in days.iter().enumerate() {
            tx.prepare_cached(
                "INSERT INTO program_day (uid, program_id, day_key, position, name, word, accent_hex, archetype, updated_at)
                 VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)",
            )?.execute(params![new_uid(), program, d.key, i as i64, d.name, d.word, d.accent_hex, d.archetype, now])?;
            let day = tx.last_insert_rowid();
            for (j, e) in d.exercises.iter().enumerate() {
                tx.prepare_cached(
                    "INSERT INTO program_slot (uid, day_id, slot_key, position, exercise_id, sets, reps, updated_at)
                     VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)",
                )?.execute(params![new_uid(), day, format!("{}-{j}", d.key), j as i64, e.lib_id, e.sets, e.reps, now])?;
            }
        }
        tx.commit()?;
        Ok(program)
    }

    /// Opens a workout on `day_key`: its session, first sitting and draft. With one already open,
    /// returns that one instead (at most one workout is open, as Kotlin's `getActiveSession`).
    pub fn start_workout(&mut self, day_key: &str, now: i64) -> Result<SessionId> {
        let tx = self.conn.transaction()?;
        let open: Option<i64> = tx.prepare_cached("SELECT id FROM session WHERE finished_at IS NULL AND deleted = 0 ORDER BY started_at DESC LIMIT 1")?
            .query_row([], |r| r.get(0)).optional()?;
        if let Some(s) = open {
            return Ok(s);
        }
        tx.prepare_cached("INSERT INTO session (uid, day_key, started_at, updated_at) VALUES (?1, ?2, ?3, ?3)")?
            .execute(params![new_uid(), day_key, now])?;
        let s = tx.last_insert_rowid();
        tx.prepare_cached("INSERT INTO session_segment (uid, session_id, started_at, last_seen_at, updated_at) VALUES (?1, ?2, ?3, ?3, ?3)")?
            .execute(params![new_uid(), s, now])?;
        tx.prepare_cached("INSERT INTO workout_draft (session_id, updated_at) VALUES (?1, ?2)")?.execute(params![s, now])?;
        tx.commit()?;
        Ok(s)
    }

    /// Logs one set into the open workout. The lift's logged exercise is made on its first set;
    /// the lift's record flags are replayed. A set whose `uid` is already stored is answered as
    /// it stands and nothing is written (a watch resending). A dumbbell or stack load the gear
    /// does not have is refused with [`AvexError::NotOwned`].
    pub fn log_set(&mut self, s: &LogSet) -> Result<Logged> {
        if let Some(uid) = &s.uid {
            let known: Option<(i64, bool)> = self.conn.prepare_cached("SELECT id, is_pr FROM logged_set WHERE uid = ?1")?
                .query_row([uid], |r| Ok((r.get(0)?, r.get(1)?))).optional()?;
            if let Some((set_id, is_pr)) = known {
                return Ok(Logged { set_id, is_pr });
            }
        }
        let Some(def) = library::by_id(&s.exercise_id) else { return invalid(format!("{} is not in the library", s.exercise_id)) };
        let load = resolve(&self.gear()?, def.unit, s.load)?;
        let now = s.completed_at;
        let tx = self.conn.transaction()?;
        open_session(&tx, s.session)?;
        let existing: Option<i64> = tx.prepare_cached(
            "SELECT id FROM logged_exercise WHERE session_id = ?1 AND exercise_id = ?2 AND deleted = 0 ORDER BY order_index LIMIT 1",
        )?.query_row(params![s.session, s.exercise_id], |r| r.get(0)).optional()?;
        let le = match existing {
            Some(le) => le,
            None => {
                tx.prepare_cached(
                    "INSERT INTO logged_exercise (uid, session_id, exercise_id, slot_key, name, unit, order_index, updated_at)
                     VALUES (?1, ?2, ?3, ?4, ?5, ?6,
                             (SELECT IFNULL(MAX(order_index) + 1, 0) FROM logged_exercise WHERE session_id = ?2 AND deleted = 0), ?7)",
                )?.execute(params![new_uid(), s.session, s.exercise_id, s.slot_key, def.name, def.unit.code(), now])?;
                tx.last_insert_rowid()
            }
        };
        tx.prepare_cached(
            "INSERT INTO logged_set (uid, logged_exercise_id, set_index, weight_text, weight_lb, plates, reps, rpe, to_failure, set_type,
                                     duration_seconds, is_assisted, completed_at, updated_at)
             VALUES (?1, ?2, (SELECT IFNULL(MAX(set_index) + 1, 0) FROM logged_set WHERE logged_exercise_id = ?2 AND deleted = 0),
                     ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?12)",
        )?.execute(params![
            s.uid.clone().unwrap_or_else(new_uid), le, load.text, load.lb, load.plates, s.reps, s.rpe, s.to_failure,
            s.warmup.then_some("warmup"), s.duration_seconds, s.assisted, now,
        ])?;
        let set_id = tx.last_insert_rowid();
        recompute_lift(&tx, &s.exercise_id, now)?;
        tx.prepare_cached("UPDATE workout_draft SET open_exercise = ?1, updated_at = ?2 WHERE session_id = ?3")?.execute(params![le, now, s.session])?;
        let is_pr: bool = tx.prepare_cached("SELECT is_pr FROM logged_set WHERE id = ?1")?.query_row([set_id], |r| r.get(0))?;
        tx.commit()?;
        Ok(Logged { set_id, is_pr })
    }

    /// The set's row with what an edit or delete needs: its exercise, lift, unit and session.
    fn set_owner(conn: &Connection, set: i64) -> Result<(i64, String, String, SessionId)> {
        conn.prepare_cached(
            "SELECT le.id, le.exercise_id, le.unit, le.session_id FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id
             JOIN session s ON s.id = le.session_id WHERE ls.id = ?1 AND ls.deleted = 0 AND le.deleted = 0 AND s.deleted = 0",
        )?.query_row([set], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?))).optional()?
            .ok_or_else(|| AvexError::NotFound(format!("No set {set}")))
    }

    /// Changes a logged set, in a workout in progress or in history. The lift's record flags are
    /// replayed (a later session's record can come or go) and finished sessions' totals follow.
    pub fn edit_set(&mut self, set: i64, e: &SetEdit, now: i64) -> Result<()> {
        let gear = self.gear()?;
        let tx = self.conn.transaction()?;
        let (_, exercise_id, unit, session) = Avex::set_owner(&tx, set)?;
        if let Some(load) = e.load {
            let unit = ExerciseUnit::from_code(&unit).unwrap_or(ExerciseUnit::Weight);
            let l = resolve(&gear, unit, load)?;
            tx.prepare_cached(&format!("UPDATE logged_set SET weight_text = ?1, weight_lb = ?2, plates = ?3, {} WHERE id = ?4", stamp("?5")))?
                .execute(params![l.text, l.lb, l.plates, set, now])?;
        }
        if let Some(reps) = e.reps {
            if reps < 0 { return invalid("Reps cannot be below zero"); }
            tx.prepare_cached(&format!("UPDATE logged_set SET reps = ?1, {} WHERE id = ?2", stamp("?3")))?.execute(params![reps, set, now])?;
        }
        if let Some(rpe) = e.rpe {
            tx.prepare_cached(&format!("UPDATE logged_set SET rpe = ?1, {} WHERE id = ?2", stamp("?3")))?.execute(params![rpe, set, now])?;
        }
        if let Some(f) = e.to_failure {
            tx.prepare_cached(&format!("UPDATE logged_set SET to_failure = ?1, {} WHERE id = ?2", stamp("?3")))?.execute(params![f, set, now])?;
        }
        if let Some(d) = e.duration_seconds {
            tx.prepare_cached(&format!("UPDATE logged_set SET duration_seconds = ?1, {} WHERE id = ?2", stamp("?3")))?.execute(params![d, set, now])?;
        }
        if let Some(a) = e.assisted {
            tx.prepare_cached(&format!("UPDATE logged_set SET is_assisted = ?1, {} WHERE id = ?2", stamp("?3")))?.execute(params![a, set, now])?;
        }
        if let Some(w) = e.warmup {
            // A history type other than warm-up (drop, myo...) is kept unless the set becomes a warm-up.
            tx.prepare_cached(&format!(
                "UPDATE logged_set SET set_type = CASE WHEN ?1 THEN 'warmup' WHEN set_type = 'warmup' THEN NULL ELSE set_type END, {}
                 WHERE id = ?2", stamp("?3")
            ))?.execute(params![w, set, now])?;
        }
        recompute_lift(&tx, &exercise_id, now)?;
        refresh_totals(&tx, session, now)?;
        tx.commit()?;
        Ok(())
    }

    /// Deletes a set (soft, a stamped change) and closes the gap: the exercise's later sets move
    /// down one `set_index`. Flags and totals follow as for an edit.
    pub fn delete_set(&mut self, set: i64, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        let (le, exercise_id, _, session) = Avex::set_owner(&tx, set)?;
        tx.prepare_cached(&format!("UPDATE logged_set SET deleted = 1, {} WHERE id = ?1", stamp("?2")))?.execute(params![set, now])?;
        let left: Vec<(i64, i64)> = tx.prepare_cached("SELECT id, set_index FROM logged_set WHERE logged_exercise_id = ?1 AND deleted = 0 ORDER BY set_index, id")?
            .query_map([le], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
        for (i, (id, index)) in left.into_iter().enumerate() {
            if index != i as i64 {
                tx.prepare_cached(&format!("UPDATE logged_set SET set_index = ?1, {} WHERE id = ?2", stamp("?3")))?.execute(params![i as i64, id, now])?;
            }
        }
        recompute_lift(&tx, &exercise_id, now)?;
        refresh_totals(&tx, session, now)?;
        tx.commit()?;
        Ok(())
    }

    /// Undo of [`Avex::delete_set`]: the same row comes back at the place it was deleted from (its
    /// `set_index`, the sets from there on moving up one), stamped as a change, and the lift's
    /// record flags and the session's totals are replayed. Only a set of a live exercise in a live
    /// session can come back; one that is not deleted is answered as it stands.
    pub fn restore_set(&mut self, set: i64, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        let row: Option<(i64, i64, bool, String, SessionId)> = tx.prepare_cached(
            "SELECT ls.logged_exercise_id, ls.set_index, ls.deleted, le.exercise_id, le.session_id FROM logged_set ls
             JOIN logged_exercise le ON le.id = ls.logged_exercise_id JOIN session s ON s.id = le.session_id
             WHERE ls.id = ?1 AND le.deleted = 0 AND s.deleted = 0",
        )?.query_row([set], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?, r.get(4)?))).optional()?;
        let Some((le, index, deleted, exercise_id, session)) = row else { return Err(AvexError::NotFound(format!("No set {set}"))) };
        if !deleted { return Ok(()); }
        let later: Vec<(i64, i64)> = tx.prepare_cached(
            "SELECT id, set_index FROM logged_set WHERE logged_exercise_id = ?1 AND deleted = 0 AND set_index >= ?2 ORDER BY set_index DESC, id DESC",
        )?.query_map(params![le, index], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
        for (id, i) in later {
            tx.prepare_cached(&format!("UPDATE logged_set SET set_index = ?1, {} WHERE id = ?2", stamp("?3")))?.execute(params![i + 1, id, now])?;
        }
        tx.prepare_cached(&format!("UPDATE logged_set SET deleted = 0, {} WHERE id = ?1", stamp("?2")))?.execute(params![set, now])?;
        recompute_lift(&tx, &exercise_id, now)?;
        refresh_totals(&tx, session, now)?;
        tx.commit()?;
        Ok(())
    }

    /// Finishes the open workout: its sittings close, its totals and each exercise's
    /// `hit_full_target` are stamped, and its draft goes.
    ///
    /// `hit_full_target` (new: Kotlin only ever imported it): the exercise fills a slot of the
    /// active program, and logged at least the slot's sets as working sets (warm-ups do not count),
    /// each at least the low end of the slot's rep range when that range is a count.
    pub fn finish_workout(&mut self, s: SessionId, now: i64) -> Result<FinishSummary> {
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        tx.prepare_cached(&format!("UPDATE session_segment SET ended_at = ?1, last_seen_at = ?1, {} WHERE session_id = ?2 AND ended_at IS NULL AND deleted = 0", stamp("?1")))?
            .execute(params![now, s])?;
        let active_ms: i64 = tx.prepare_cached("SELECT IFNULL(SUM(MAX(ended_at - started_at, 0)), 0) FROM session_segment WHERE session_id = ?1 AND deleted = 0")?
            .query_row([s], |r| r.get(0))?;
        // (logged exercise, stored flag, the slot's sets and reps)
        type Target = (i64, bool, Option<(u32, String)>);
        let targets: Vec<Target> = tx.prepare_cached(
            "SELECT le.id, le.hit_full_target, (SELECT ps.sets FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id JOIN program p ON p.id = pd.program_id
                     WHERE ps.slot_key = le.slot_key AND p.id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1) AND p.deleted = 0 AND pd.deleted = 0 AND ps.deleted = 0),
                    (SELECT ps.reps FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id JOIN program p ON p.id = pd.program_id
                     WHERE ps.slot_key = le.slot_key AND p.id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1) AND p.deleted = 0 AND pd.deleted = 0 AND ps.deleted = 0)
             FROM logged_exercise le WHERE le.session_id = ?1 AND le.deleted = 0",
        )?.query_map([s], |r| {
            let sets: Option<u32> = r.get(2)?;
            let reps: Option<String> = r.get(3)?;
            Ok((r.get(0)?, r.get(1)?, sets.zip(reps)))
        })?.collect::<rusqlite::Result<_>>()?;
        for (le, stored, slot) in targets {
            let hit = match slot {
                None => false,
                Some((sets, reps)) => {
                    let working: Vec<i32> = tx.prepare_cached(
                        "SELECT reps FROM logged_set WHERE logged_exercise_id = ?1 AND deleted = 0 AND IFNULL(set_type, '') <> 'warmup'",
                    )?.query_map([le], |r| r.get(0))?.collect::<rusqlite::Result<_>>()?;
                    let low = low_reps(&reps);
                    working.len() >= sets as usize && working.iter().all(|r| low.is_none_or(|l| *r >= l))
                }
            };
            if hit != stored {
                tx.prepare_cached(&format!("UPDATE logged_exercise SET hit_full_target = ?1, {} WHERE id = ?2", stamp("?3")))?.execute(params![hit, le, now])?;
            }
        }
        let t = totals_of(&tx, s)?;
        let active_seconds = active_ms / 1000;
        tx.prepare_cached(&format!(
            "UPDATE session SET finished_at = ?1, active_seconds = ?2, total_volume_lb = ?3, set_count = ?4, pr_count = ?5, {} WHERE id = ?6",
            stamp("?1")
        ))?.execute(params![now, active_seconds, t.volume_lb, t.set_count, t.pr_count, s])?;
        tx.prepare_cached("DELETE FROM workout_draft WHERE session_id = ?1")?.execute([s])?;
        tx.commit()?;
        Ok(FinishSummary { session: s, total_volume_lb: t.volume_lb, set_count: t.set_count, pr_count: t.pr_count, active_seconds })
    }

    /// Throws a workout away: the session and everything under it are soft-deleted, each a stamped
    /// change, and the draft goes. The lifts it logged are replayed, so a later record it held
    /// back comes back.
    pub fn discard_workout(&mut self, s: SessionId, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        let live: bool = tx.prepare_cached("SELECT deleted = 0 FROM session WHERE id = ?1")?.query_row([s], |r| r.get(0)).optional()?.unwrap_or(false);
        if !live {
            return Err(AvexError::NotFound(format!("No workout {s}")));
        }
        soft_delete_session(&tx, s, now)?;
        tx.commit()?;
        Ok(())
    }
}

/// Soft-deletes a session and everything under it, each a stamped change, drops its draft and
/// replays the lifts it logged (a later record it held back comes back).
pub(crate) fn soft_delete_session(tx: &Connection, s: SessionId, now: i64) -> Result<()> {
    let lifts: Vec<String> = tx.prepare_cached("SELECT DISTINCT exercise_id FROM logged_exercise WHERE session_id = ?1 AND deleted = 0")?
        .query_map([s], |r| r.get(0))?.collect::<rusqlite::Result<_>>()?;
    tx.prepare_cached(&format!(
        "UPDATE logged_set SET deleted = 1, {} WHERE deleted = 0 AND logged_exercise_id IN (SELECT id FROM logged_exercise WHERE session_id = ?1)",
        stamp("?2")
    ))?.execute(params![s, now])?;
    for t in ["logged_exercise", "session_segment", "rest_event", "hr_sample"] {
        tx.prepare_cached(&format!("UPDATE {t} SET deleted = 1, {} WHERE session_id = ?1 AND deleted = 0", stamp("?2")))?.execute(params![s, now])?;
    }
    tx.prepare_cached(&format!("UPDATE session SET deleted = 1, {} WHERE id = ?1", stamp("?2")))?.execute(params![s, now])?;
    tx.prepare_cached("DELETE FROM workout_draft WHERE session_id = ?1")?.execute([s])?;
    for lift in lifts {
        recompute_lift(tx, &lift, now)?;
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::program::GeneratedExercise;

    const DB: &str = "db-bench-press";
    const STACK: &str = "mwm-seated-bench-press";
    const BW: &str = "push-up";

    fn set(session: SessionId, ex: &str, load: Load, reps: i32, at: i64) -> LogSet {
        LogSet {
            session, exercise_id: ex.into(), slot_key: None, uid: None, load, reps, rpe: None, to_failure: false,
            duration_seconds: None, assisted: false, warmup: false, completed_at: at,
        }
    }

    /// A finished workout of `(lift, load, reps)` sets, started at `at`.
    fn workout(a: &mut Avex, at: i64, sets: &[(&str, Load, i32)]) -> SessionId {
        let s = a.start_workout("push", at).unwrap();
        for (i, (ex, load, reps)) in sets.iter().enumerate() {
            a.log_set(&set(s, ex, *load, *reps, at + 1 + i as i64)).unwrap();
        }
        a.finish_workout(s, at + 3_600_000).unwrap();
        s
    }

    fn flags(a: &Avex, s: SessionId) -> Vec<bool> {
        a.exercises_of(s).unwrap().iter().flat_map(|e| e.sets.iter().map(|x| x.is_pr)).collect()
    }

    fn session(a: &Avex, s: SessionId) -> (f64, i64, i64) {
        a.conn.query_row("SELECT total_volume_lb, set_count, pr_count FROM session WHERE id = ?1", [s], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?))).unwrap()
    }

    #[test]
    fn log_set_creates_the_exercise_once_and_numbers_the_sets() {
        let mut a = Avex::open_in_memory().unwrap();
        let s = a.start_workout("push", 1_000).unwrap();
        for i in 0..3 {
            a.log_set(&set(s, DB, Load::Lb(20.0), 10, 2_000 + i)).unwrap();
        }
        a.log_set(&set(s, BW, Load::Bodyweight, 15, 3_000)).unwrap();
        let w = a.active_workout().unwrap().unwrap();
        assert_eq!(w.exercises.len(), 2);
        let db = &w.exercises[0];
        assert_eq!((db.exercise_id.as_str(), db.name.as_str(), db.unit.as_str(), db.order_index), (DB, "DB Bench Press", "db", 0));
        assert_eq!(db.sets.iter().map(|x| x.set_index).collect::<Vec<_>>(), [0, 1, 2]);
        assert_eq!((db.sets[0].weight_text.as_str(), db.sets[0].weight_lb), ("20", Some(20.0)));
        assert_eq!((w.exercises[1].order_index, w.exercises[1].sets[0].weight_text.as_str(), w.exercises[1].sets[0].weight_lb), (1, "BW", None));
        assert_eq!(w.draft.unwrap().open_exercise, Some(w.exercises[1].id));
    }

    #[test]
    fn a_resent_watch_set_logs_nothing() {
        let mut a = Avex::open_in_memory().unwrap();
        let s = a.start_workout("push", 1_000).unwrap();
        let first = a.log_set(&LogSet { uid: Some("watch-1".into()), ..set(s, DB, Load::Lb(20.0), 10, 2_000) }).unwrap();
        let cursor = a.cursor().unwrap();
        let again = a.log_set(&LogSet { uid: Some("watch-1".into()), ..set(s, DB, Load::Lb(20.0), 10, 2_500) }).unwrap();
        assert_eq!(first, again);
        assert_eq!(a.cursor().unwrap(), cursor, "not a row touched");
        assert_eq!(a.active_workout().unwrap().unwrap().exercises[0].sets.len(), 1);
    }

    #[test]
    fn a_load_the_gear_does_not_have_is_refused() {
        let mut a = Avex::open_in_memory().unwrap();
        let s = a.start_workout("push", 1_000).unwrap();
        assert!(matches!(a.log_set(&set(s, DB, Load::Lb(15.0), 10, 2_000)), Err(AvexError::NotOwned(m)) if m == "You have no 15 lb dumbbells"));
        assert!(matches!(a.log_set(&set(s, STACK, Load::Lb(20.0), 10, 2_000)), Err(AvexError::NotOwned(_))), "not whole plates");
        a.set_setting("stack_plates", "10", 1_500).unwrap();
        assert!(matches!(a.log_set(&set(s, STACK, Load::Plates(11.0), 10, 2_000)), Err(AvexError::NotOwned(_))), "past the stack");
        assert!(a.log_set(&set(s, STACK, Load::Plates(10.0), 10, 2_000)).is_ok());
        assert!(matches!(a.log_set(&set(s, DB, Load::Plates(2.0), 10, 2_000)), Err(AvexError::Invalid(_))));
        assert!(matches!(a.log_set(&set(s, BW, Load::Lb(20.0), 10, 2_000)), Err(AvexError::Invalid(_))));
        assert!(matches!(a.log_set(&set(s, "no-such-lift", Load::Bodyweight, 10, 2_000)), Err(AvexError::Invalid(_))));
        // A pair bought later is a load the owner has.
        a.conn.execute("INSERT INTO dumbbell (uid, weight_lb, updated_at) VALUES ('db:15', 15, 3000)", []).unwrap();
        assert!(a.log_set(&set(s, DB, Load::Lb(15.0), 10, 4_000)).is_ok());
        // A refused edit changes nothing.
        let id = a.active_workout().unwrap().unwrap().exercises[1].sets[0].id;
        assert!(matches!(a.edit_set(id, &SetEdit { load: Some(Load::Lb(12.5)), ..Default::default() }, 5_000), Err(AvexError::NotOwned(_))));
    }

    #[test]
    fn a_plates_load_stores_the_count_and_the_pounds() {
        let mut a = Avex::open_in_memory().unwrap();
        a.set_setting("plate_weight_lb", "15", 1).unwrap();
        let s = a.start_workout("push", 1_000).unwrap();
        a.log_set(&set(s, STACK, Load::Plates(5.0), 10, 2_000)).unwrap();
        a.log_set(&set(s, STACK, Load::Lb(90.0), 8, 2_001)).unwrap();
        let sets = &a.active_workout().unwrap().unwrap().exercises[0].sets;
        assert_eq!((sets[0].weight_text.as_str(), sets[0].plates, sets[0].weight_lb), ("5 plates", Some(5.0), Some(75.0)));
        assert_eq!((sets[1].weight_text.as_str(), sets[1].plates, sets[1].weight_lb), ("6 plates", Some(6.0), Some(90.0)));
    }

    #[test]
    fn the_first_time_on_a_lift_is_no_record() {
        let mut a = Avex::open_in_memory().unwrap();
        let first = workout(&mut a, 0, &[(DB, Load::Lb(10.0), 10), (DB, Load::Lb(20.0), 10)]);
        assert_eq!(flags(&a, first), [false, false]);
        assert_eq!(session(&a, first).2, 0);
        let second = workout(&mut a, 86_400_000, &[(DB, Load::Lb(20.0), 12), (DB, Load::Lb(10.0), 12)]);
        assert_eq!(flags(&a, second), [true, false], "heavier at the same or more reps; a lighter set after is not");
        assert_eq!(session(&a, second).2, 1);
    }

    #[test]
    fn bodyweight_timed_and_assisted_sets_are_never_records() {
        let mut a = Avex::open_in_memory().unwrap();
        workout(&mut a, 0, &[(DB, Load::Lb(10.0), 5), (BW, Load::Bodyweight, 5)]);
        let s = a.start_workout("push", 86_400_000).unwrap();
        let bw = a.log_set(&set(s, BW, Load::Bodyweight, 30, 86_400_001)).unwrap();
        let held = a.log_set(&LogSet { duration_seconds: Some(60), ..set(s, DB, Load::Lb(20.0), 60, 86_400_002) }).unwrap();
        let helped = a.log_set(&LogSet { assisted: true, ..set(s, DB, Load::Lb(20.0), 10, 86_400_003) }).unwrap();
        assert!(!bw.is_pr && !held.is_pr && !helped.is_pr);
        let real = a.log_set(&set(s, DB, Load::Lb(20.0), 5, 86_400_004)).unwrap();
        assert!(real.is_pr, "the hold and the assisted set did not raise the bar");
    }

    #[test]
    fn edit_and_delete_reindex_and_reflag() {
        let mut a = Avex::open_in_memory().unwrap();
        workout(&mut a, 0, &[(DB, Load::Lb(10.0), 10)]);
        let s = a.start_workout("push", 86_400_000).unwrap();
        let ids: Vec<i64> = [10.0, 20.0, 10.0].iter().enumerate()
            .map(|(i, w)| a.log_set(&set(s, DB, Load::Lb(*w), 10, 86_400_001 + i as i64)).unwrap().set_id).collect();
        assert_eq!(flags(&a, s), [false, true, false]);
        // The record goes when its set is made lighter, and comes back on the set made heavier.
        a.edit_set(ids[1], &SetEdit { load: Some(Load::Lb(10.0)), ..Default::default() }, 86_500_000).unwrap();
        assert_eq!(flags(&a, s), [false, false, false]);
        a.edit_set(ids[2], &SetEdit { load: Some(Load::Lb(20.0)), reps: Some(12), ..Default::default() }, 86_500_001).unwrap();
        assert_eq!(flags(&a, s), [false, false, true]);
        a.edit_set(ids[2], &SetEdit { warmup: Some(true), ..Default::default() }, 86_500_002).unwrap();
        assert!(a.active_workout().unwrap().unwrap().exercises[0].sets[2].is_warmup());
        // Deleting the middle set closes the gap; deleting the record clears the flags.
        a.delete_set(ids[1], 86_500_003).unwrap();
        let sets = a.active_workout().unwrap().unwrap().exercises[0].sets.clone();
        assert_eq!(sets.iter().map(|x| (x.id, x.set_index)).collect::<Vec<_>>(), [(ids[0], 0), (ids[2], 1)]);
        a.delete_set(ids[2], 86_500_004).unwrap();
        let e = &a.active_workout().unwrap().unwrap().exercises[0];
        assert!(!e.was_pr && !e.sets[0].is_pr);
        assert!(matches!(a.edit_set(ids[2], &SetEdit::default(), 86_500_005), Err(AvexError::NotFound(_))), "a deleted set");
    }

    #[test]
    fn editing_an_old_set_moves_a_later_sessions_record_and_pr_count() {
        let mut a = Avex::open_in_memory().unwrap();
        let one = workout(&mut a, 0, &[(DB, Load::Lb(10.0), 10)]);
        let two = workout(&mut a, 86_400_000, &[(DB, Load::Lb(10.0), 10)]);
        let three = workout(&mut a, 2 * 86_400_000, &[(DB, Load::Lb(20.0), 10)]);
        assert_eq!((session(&a, three).2, flags(&a, three)), (1, vec![true]));
        // Session two was really 20s: three no longer beats it, and two is now a record.
        let old = a.exercises_of(two).unwrap()[0].sets[0].id;
        a.edit_set(old, &SetEdit { load: Some(Load::Lb(20.0)), ..Default::default() }, 3 * 86_400_000).unwrap();
        assert_eq!((session(&a, two).2, flags(&a, two)), (1, vec![true]));
        assert_eq!((session(&a, three).2, flags(&a, three)), (0, vec![false]));
        assert_eq!(session(&a, two).0, 200.0, "the finished session's volume follows");
        assert_eq!(session(&a, one).2, 0);
    }

    #[test]
    fn finish_totals_are_the_volume_rule_and_the_sittings() {
        let mut a = Avex::open_in_memory().unwrap();
        let s = a.start_workout("push", 1_000).unwrap();
        a.log_set(&set(s, DB, Load::Lb(20.0), 10, 2_000)).unwrap();
        a.log_set(&LogSet { warmup: true, ..set(s, DB, Load::Lb(10.0), 12, 2_001) }).unwrap();
        a.log_set(&set(s, STACK, Load::Plates(4.0), 8, 2_002)).unwrap();
        a.log_set(&set(s, BW, Load::Bodyweight, 20, 2_003)).unwrap();
        a.log_set(&LogSet { duration_seconds: Some(45), ..set(s, DB, Load::Lb(20.0), 45, 2_004) }).unwrap();
        let sets: Vec<_> = a.exercises_of(s).unwrap().iter().flat_map(|e| e.sets.clone()).map(|x| (x.weight_lb, x.reps, x.duration_seconds)).collect();
        let f = a.finish_workout(s, 61_000).unwrap();
        assert_eq!(f.total_volume_lb, crate::units::session_volume_lb(sets));
        assert_eq!(f.total_volume_lb, 200.0 + 120.0 + 4.0 * 15.0 * 8.0, "warm-ups count, holds and bodyweight do not");
        assert_eq!((f.set_count, f.pr_count, f.active_seconds), (5, 0, 60));
        assert_eq!(session(&a, s), (f.total_volume_lb, 5, 0));
        assert!(a.active_workout().unwrap().is_none());
        let draft: i64 = a.conn.query_row("SELECT COUNT(*) FROM workout_draft", [], |r| r.get(0)).unwrap();
        assert_eq!(draft, 0);
        assert!(matches!(a.log_set(&set(s, DB, Load::Lb(20.0), 10, 70_000)), Err(AvexError::Invalid(_))), "a finished workout");
        assert!(matches!(a.finish_workout(s, 70_000), Err(AvexError::Invalid(_))));
    }

    #[test]
    fn hit_full_target_reads_the_active_programs_slot() {
        let mut a = Avex::open_in_memory().unwrap();
        let day = GeneratedDay {
            key: "push".into(), name: "Push".into(), word: "PUSH".into(), accent_hex: "#fff".into(), archetype: "push".into(),
            exercises: vec![GeneratedExercise { lib_id: DB.into(), sets: 2, reps: "8-12".into() }],
        };
        a.save_program(&GenerationParams::new(3), &Preferences::default(), 7, &[day], 0).unwrap();
        let s = a.start_workout("push", 1_000).unwrap();
        let slot = Some("push-0".to_string());
        a.log_set(&LogSet { slot_key: slot.clone(), warmup: true, ..set(s, DB, Load::Lb(10.0), 12, 1_500) }).unwrap();
        a.log_set(&LogSet { slot_key: slot.clone(), ..set(s, DB, Load::Lb(20.0), 9, 2_000) }).unwrap();
        a.log_set(&LogSet { slot_key: slot, ..set(s, DB, Load::Lb(20.0), 8, 2_001) }).unwrap();
        a.finish_workout(s, 3_000).unwrap();
        assert!(a.exercises_of(s).unwrap()[0].hit_full_target);
        let short = workout(&mut a, 10_000, &[(DB, Load::Lb(20.0), 10)]);
        assert!(!a.exercises_of(short).unwrap()[0].hit_full_target, "no slot named");
        assert_eq!(low_reps("8-12"), Some(8));
        assert_eq!(low_reps("10/leg"), Some(10));
        assert_eq!(low_reps("30-60s"), None);
        assert_eq!(low_reps("AMRAP"), None);
    }

    #[test]
    fn there_is_one_open_workout_at_most() {
        let mut a = Avex::open_in_memory().unwrap();
        let s = a.start_workout("push", 1_000).unwrap();
        assert_eq!(a.start_workout("pull", 2_000).unwrap(), s);
        let open: i64 = a.conn.query_row("SELECT COUNT(*) FROM session WHERE finished_at IS NULL", [], |r| r.get(0)).unwrap();
        assert_eq!(open, 1);
        a.finish_workout(s, 3_000).unwrap();
        assert_ne!(a.start_workout("pull", 4_000).unwrap(), s);
    }

    #[test]
    fn a_discarded_workout_hides_its_children_and_gives_back_records() {
        let mut a = Avex::open_in_memory().unwrap();
        workout(&mut a, 0, &[(DB, Load::Lb(10.0), 10)]);
        let gone = workout(&mut a, 86_400_000, &[(DB, Load::Lb(20.0), 10)]);
        let later = workout(&mut a, 2 * 86_400_000, &[(DB, Load::Lb(20.0), 12)]);
        assert_eq!(flags(&a, later), [true]);
        a.discard_workout(gone, 3 * 86_400_000).unwrap();
        assert_eq!(a.lift_sets(DB).unwrap().len(), 2);
        assert_eq!(a.last_session_of(DB, Some(later)).unwrap().unwrap().started_at, 0);
        assert!(a.exercises_of(gone).unwrap().is_empty());
        let live: i64 = a.conn.query_row(
            "SELECT (SELECT COUNT(*) FROM session_segment WHERE session_id = ?1 AND deleted = 0)
                  + (SELECT COUNT(*) FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id WHERE le.session_id = ?1 AND ls.deleted = 0)",
            [gone], |r| r.get(0)).unwrap();
        assert_eq!(live, 0, "each child soft-deleted, a stamped change");
        assert_eq!(flags(&a, later), [true], "still beats the 10s");
        assert!(matches!(a.discard_workout(gone, 4 * 86_400_000), Err(AvexError::NotFound(_))));
        // An open workout discarded leaves no draft and no open workout.
        let open = a.start_workout("push", 5 * 86_400_000).unwrap();
        a.discard_workout(open, 5 * 86_400_000 + 1).unwrap();
        assert!(a.active_workout().unwrap().is_none());
    }

    #[test]
    fn last_session_of_skips_the_workout_in_progress() {
        let mut a = Avex::open_in_memory().unwrap();
        assert!(a.last_session_of(DB, None).unwrap().is_none());
        let before = workout(&mut a, 0, &[(DB, Load::Lb(10.0), 10), (DB, Load::Lb(20.0), 8)]);
        workout(&mut a, 1_000_000, &[(BW, Load::Bodyweight, 10)]);
        let s = a.start_workout("push", 2_000_000).unwrap();
        a.log_set(&set(s, DB, Load::Lb(20.0), 10, 2_000_001)).unwrap();
        let last = a.last_session_of(DB, Some(s)).unwrap().unwrap();
        assert_eq!((last.session, last.started_at), (before, 0));
        assert_eq!(last.sets.iter().map(|x| (x.weight_lb, x.reps)).collect::<Vec<_>>(), [(Some(10.0), 10), (Some(20.0), 8)]);
        assert_eq!(a.last_session_of(DB, None).unwrap().unwrap().session, before, "an open workout is not a last session");
        let all = a.lift_sets(DB).unwrap();
        assert_eq!(all.iter().map(|(at, _)| *at).collect::<Vec<_>>(), [0, 0, 2_000_000]);
    }

    #[test]
    fn a_saved_program_reads_back_and_replaces_the_active_one() {
        let mut a = Avex::open_in_memory().unwrap();
        assert!(a.program().unwrap().is_none());
        let mut params = GenerationParams::new(4);
        params.priority_muscles.insert(library::MuscleGroup::Chest);
        params.volume_bias.insert(library::MuscleGroup::Back, -2);
        params.problem_areas.push(library::ProblemArea::Knees);
        params.session_minutes = Some(45);
        params.adapt = true;
        let prefs = Preferences { liked: [DB.to_string()].into(), ..Default::default() };
        let days: Vec<GeneratedDay> = ["upper", "lower"].iter().map(|k| GeneratedDay {
            key: k.to_string(), name: k.to_uppercase(), word: k.to_string(), accent_hex: "#123456".into(), archetype: k.to_string(),
            exercises: vec![
                GeneratedExercise { lib_id: DB.into(), sets: 3, reps: "8-10".into() },
                GeneratedExercise { lib_id: STACK.into(), sets: 2, reps: "10-12".into() },
            ],
        }).collect();
        let first = a.save_program(&params, &prefs, 42, &days, 1_000).unwrap();
        let second = a.save_program(&params, &prefs, 43, &days[..1], 2_000).unwrap();
        let p = a.program().unwrap().unwrap();
        assert_eq!((p.id, p.seed, p.created_at), (second, 43, 2_000));
        assert_eq!((&p.params, &p.prefs), (&params, &prefs));
        assert_eq!(p.days.len(), 1);
        let slots: Vec<_> = p.days[0].slots.iter().map(|s| (s.slot_key.as_str(), s.exercise_id.as_str(), s.sets, s.reps.as_str(), s.source.as_str())).collect();
        assert_eq!(slots, [("upper-0", DB, 3, "8-10", "coach"), ("upper-1", STACK, 2, "10-12", "coach")]);
        let active: Vec<(i64, bool)> = a.conn.prepare("SELECT id, active FROM program ORDER BY id").unwrap()
            .query_map([], |r| Ok((r.get(0)?, r.get(1)?))).unwrap().map(|r| r.unwrap()).collect();
        assert_eq!(active, [(first, false), (second, true)], "the old one is kept, inactive");
    }

    #[test]
    fn the_gear_reads_the_dumbbells_and_the_settings() {
        let mut a = Avex::open_in_memory().unwrap();
        assert_eq!(a.gear().unwrap(), Gear::default());
        a.set_setting("plate_weight_lb", "12.5", 1).unwrap();
        a.set_setting("stack_plates", "16", 1).unwrap();
        a.conn.execute("UPDATE dumbbell SET deleted = 1, updated_at = 2 WHERE uid = 'db:10'", []).unwrap();
        assert_eq!(a.gear().unwrap(), Gear { dumbbells_lb: vec![20.0], plate_lb: 12.5, stack_plates: Some(16) });
    }

    #[test]
    fn every_write_is_a_stamped_numbered_change() {
        let mut a = Avex::open_in_memory().unwrap();
        let s = a.start_workout("push", 1_000).unwrap();
        let id = a.log_set(&set(s, DB, Load::Lb(20.0), 10, 2_000)).unwrap().set_id;
        let row = |a: &Avex| -> (i64, i64) { a.conn.query_row("SELECT updated_at, seq FROM logged_set WHERE id = ?1", [id], |r| Ok((r.get(0)?, r.get(1)?))).unwrap() };
        let (at, seq) = row(&a);
        assert_eq!(at, 2_000);
        // An edit from a clock behind the row still moves the stamp on, and takes a new number.
        a.edit_set(id, &SetEdit { reps: Some(11), ..Default::default() }, 500).unwrap();
        let (at2, seq2) = row(&a);
        assert_eq!(at2, 2_001);
        assert!(seq2 > seq);
        assert_eq!(seq2, a.conn.query_row("SELECT MAX(seq) FROM logged_set", [], |r| r.get::<_, i64>(0)).unwrap());
    }
}

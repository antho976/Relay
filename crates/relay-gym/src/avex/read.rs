//! The store's stage 1 reads (RS_STORE.md section 6). Every read skips soft-deleted rows, and a
//! session's exercises and sets come in two queries grouped here, never one per exercise.

use super::{Avex, AvexError, Result, SessionId};
use crate::e1rm::LiftSet;
use crate::gear::Gear;
use crate::generator::{GenerationParams, Preferences};
use crate::units::PLATE_LB;
use rusqlite::{OptionalExtension, Row};
use std::collections::{BTreeMap, HashMap};

#[derive(Debug, Clone, PartialEq)]
pub struct SessionRow {
    pub id: SessionId,
    pub uid: String,
    pub day_key: String,
    pub started_at: i64,
    pub finished_at: Option<i64>,
    pub active_seconds: i64,
    pub total_volume_lb: f64,
    pub pr_count: i64,
    pub set_count: i64,
    pub session_type: String,
    pub intensity: String,
    pub is_untracked: bool,
    pub journal: String,
}

#[derive(Debug, Clone, PartialEq)]
pub struct LoggedExercise {
    pub id: i64,
    pub uid: String,
    pub exercise_id: String,
    pub slot_key: Option<String>,
    pub name: String,
    /// `db|wt|plates|bw`, as logged.
    pub unit: String,
    pub order_index: i64,
    pub difficulty: Option<String>,
    pub hit_full_target: bool,
    pub was_pr: bool,
    pub skipped: bool,
    pub note: String,
    /// In `set_index` order.
    pub sets: Vec<LoggedSet>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct LoggedSet {
    pub id: i64,
    pub uid: String,
    pub set_index: i64,
    pub weight_text: String,
    /// Total pounds (one dumbbell for a dumbbell lift); `None` for bodyweight.
    pub weight_lb: Option<f64>,
    /// The plate count as logged, plates lifts only.
    pub plates: Option<f64>,
    pub reps: i32,
    pub rpe: Option<f64>,
    pub to_failure: bool,
    pub duration_seconds: Option<i32>,
    pub assisted: bool,
    /// `warmup`, or a Kotlin type from history (`drop`, `myo`...); `None` for a working set.
    pub set_type: Option<String>,
    pub completed_at: i64,
    pub is_pr: bool,
    /// The rest taken after this set as the store logged it when that rest ended (`rest_event`:
    /// from this set's stamp to Done or the next set), seconds. Filled for one session's sets
    /// ([`Avex::exercises_of`], so the open workout's); `None` elsewhere and when no rest was logged.
    pub rested_seconds: Option<i64>,
}

impl LoggedSet {
    pub fn is_warmup(&self) -> bool { self.set_type.as_deref() == Some("warmup") }

    /// What the record and e1rm rules read.
    pub fn lift(&self) -> LiftSet {
        LiftSet { weight_lb: self.weight_lb, reps: self.reps, assisted: self.assisted, duration_seconds: self.duration_seconds }
    }

    /// What the coach's progression rules read (the store keeps no per-set easy/hard tag).
    pub fn prog(&self) -> crate::progression::ProgSet {
        crate::progression::ProgSet {
            weight_lb: self.weight_lb, reps: self.reps, rpe: self.rpe, assisted: self.assisted, duration_seconds: self.duration_seconds,
            to_failure: self.to_failure, set_type: self.set_type.clone(), difficulty_tag: None,
        }
    }
}

/// The in-progress workout's screen state (local only).
#[derive(Debug, Clone, PartialEq)]
pub struct Draft {
    pub open_exercise: Option<i64>,
    pub rest_ends_at: Option<i64>,
    pub rest_total: Option<i64>,
    pub rest_paused_remaining: Option<i64>,
    /// JSON array of the warm-up drills ticked.
    pub warmup_done: String,
    pub minutes_left: Option<i64>,
    /// JSON object, slot key to library id.
    pub today_swaps: String,
    /// JSON array of the library ids declared done early (migration 2).
    pub finished_early: String,
    /// JSON array of the library ids the last time fit skipped (migration 2); `minutes_left` is
    /// the minutes it was asked for.
    pub fit_skipped: String,
    /// The warm-up page is done for this workout (migration 3).
    pub lifting: bool,
    /// The library id of the lift the screen shows (migration 3).
    pub open_lift: Option<String>,
    /// The running rest's end on the wall clock (migration 5); `rest_ends_at` is on the boot clock.
    pub rest_ends_wall: Option<i64>,
}

impl Draft {
    /// The rest timer this draft holds, in [`crate::rest::RestTimer`]'s own fields.
    pub fn rest_timer(&self) -> Option<crate::rest::RestTimer> {
        let (Some(total), Some(end)) = (self.rest_total, self.rest_ends_at) else { return None };
        Some(crate::rest::RestTimer {
            total_seconds: total.clamp(0, u32::MAX as i64) as u32, end_at_ms: end,
            paused_remaining: self.rest_paused_remaining.map(|p| p.clamp(0, u32::MAX as i64) as u32),
        })
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct ActiveWorkout {
    pub session: SessionRow,
    pub exercises: Vec<LoggedExercise>,
    pub draft: Option<Draft>,
}

/// One earlier session of a lift: when, and its sets in order.
#[derive(Debug, Clone, PartialEq)]
pub struct LiftSession {
    pub session: SessionId,
    pub started_at: i64,
    pub sets: Vec<LoggedSet>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct ProgramSlot {
    pub id: i64,
    pub slot_key: String,
    pub position: i64,
    pub exercise_id: String,
    pub sets: u32,
    pub reps: String,
    pub source: String,
    pub locked: bool,
    pub cue: String,
    /// The lift the plan gave the slot, while an every-week swap holds another (migration 4).
    pub original_exercise_id: Option<String>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct ProgramDay {
    pub id: i64,
    pub day_key: String,
    pub position: i64,
    pub name: String,
    pub word: String,
    pub accent_hex: String,
    pub archetype: String,
    pub weekday: Option<i64>,
    pub slots: Vec<ProgramSlot>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct Program {
    pub id: i64,
    pub uid: String,
    pub created_at: i64,
    pub seed: i64,
    pub params: GenerationParams,
    pub prefs: Preferences,
    pub days: Vec<ProgramDay>,
}

pub(crate) const SESSION_COLS: &str = "id, uid, day_key, started_at, finished_at, active_seconds, total_volume_lb, pr_count, set_count, session_type, intensity, is_untracked, journal";

pub(crate) fn session_row(r: &Row) -> rusqlite::Result<SessionRow> {
    Ok(SessionRow {
        id: r.get(0)?, uid: r.get(1)?, day_key: r.get(2)?, started_at: r.get(3)?, finished_at: r.get(4)?, active_seconds: r.get(5)?,
        total_volume_lb: r.get(6)?, pr_count: r.get(7)?, set_count: r.get(8)?, session_type: r.get(9)?, intensity: r.get(10)?,
        is_untracked: r.get(11)?, journal: r.get(12)?,
    })
}

/// `logged_set` columns for [`set_row`], prefixed `ls.`.
pub(crate) const EXERCISE_COLS: &str = "id, uid, exercise_id, slot_key, name, unit, order_index, difficulty, hit_full_target, was_pr, skipped, note";

/// A [`LoggedExercise`] (no sets yet) from [`EXERCISE_COLS`] starting at column `at`.
pub(crate) fn exercise_row(r: &Row, at: usize) -> rusqlite::Result<LoggedExercise> {
    Ok(LoggedExercise {
        id: r.get(at)?, uid: r.get(at + 1)?, exercise_id: r.get(at + 2)?, slot_key: r.get(at + 3)?, name: r.get(at + 4)?, unit: r.get(at + 5)?,
        order_index: r.get(at + 6)?, difficulty: r.get(at + 7)?, hit_full_target: r.get(at + 8)?, was_pr: r.get(at + 9)?, skipped: r.get(at + 10)?,
        note: r.get(at + 11)?, sets: Vec::new(),
    })
}

pub(crate) const SET_COLS: &str = "ls.id, ls.uid, ls.set_index, ls.weight_text, ls.weight_lb, ls.plates, ls.reps, ls.rpe, ls.to_failure, ls.duration_seconds, ls.is_assisted, ls.set_type, ls.completed_at, ls.is_pr";

pub(crate) fn set_row(r: &Row, at: usize) -> rusqlite::Result<LoggedSet> {
    Ok(LoggedSet {
        id: r.get(at)?, uid: r.get(at + 1)?, set_index: r.get(at + 2)?, weight_text: r.get(at + 3)?, weight_lb: r.get(at + 4)?,
        plates: r.get(at + 5)?, reps: r.get(at + 6)?, rpe: r.get(at + 7)?, to_failure: r.get(at + 8)?, duration_seconds: r.get(at + 9)?,
        assisted: r.get(at + 10)?, set_type: r.get(at + 11)?, completed_at: r.get(at + 12)?, is_pr: r.get(at + 13)?,
        rested_seconds: None,
    })
}

fn json_err(e: serde_json::Error) -> AvexError {
    AvexError::Invalid(format!("avex.db holds a program whose inputs do not read: {e}"))
}

/// `program.params`: the generator's inputs and the preferences it was given, as one JSON object.
pub(crate) fn params_json(p: &GenerationParams, prefs: &Preferences) -> serde_json::Value {
    serde_json::json!({
        "days_per_week": p.days_per_week, "emphasis": p.emphasis, "goal": p.goal, "experience": p.experience,
        "problem_areas": p.problem_areas, "priority_muscles": p.priority_muscles, "skip_muscles": p.skip_muscles,
        "light_muscles": p.light_muscles, "pinned": p.pinned, "deload": p.deload, "volume_bias": p.volume_bias,
        "personal_caps": p.personal_caps, "avoid": p.avoid, "session_minutes": p.session_minutes, "max_lifts": p.max_lifts,
        "adapt": p.adapt, "premade": p.premade,
        "liked": prefs.liked, "disliked": prefs.disliked, "recent": prefs.recent,
    })
}

fn params_from(text: &str) -> Result<(GenerationParams, Preferences)> {
    let v: serde_json::Value = serde_json::from_str(text).map_err(json_err)?;
    fn field<T: serde::de::DeserializeOwned + Default>(v: &serde_json::Value, k: &str) -> Result<T> {
        match v.get(k) {
            None | Some(serde_json::Value::Null) => Ok(T::default()),
            Some(x) => serde_json::from_value(x.clone()).map_err(json_err),
        }
    }
    let mut p = GenerationParams::new(field(&v, "days_per_week")?);
    p.emphasis = field(&v, "emphasis")?;
    p.goal = field(&v, "goal")?;
    p.experience = field(&v, "experience")?;
    p.problem_areas = field(&v, "problem_areas")?;
    p.priority_muscles = field(&v, "priority_muscles")?;
    p.skip_muscles = field(&v, "skip_muscles")?;
    p.light_muscles = field(&v, "light_muscles")?;
    p.pinned = field(&v, "pinned")?;
    p.deload = field(&v, "deload")?;
    p.volume_bias = field(&v, "volume_bias")?;
    p.personal_caps = field(&v, "personal_caps")?;
    p.avoid = field(&v, "avoid")?;
    p.session_minutes = field(&v, "session_minutes")?;
    p.max_lifts = field(&v, "max_lifts")?;
    p.adapt = field(&v, "adapt")?;
    p.premade = field(&v, "premade")?;
    let prefs = Preferences { liked: field(&v, "liked")?, disliked: field(&v, "disliked")?, recent: field(&v, "recent")? };
    Ok((p, prefs))
}

/// The active program's inputs alone, without its days (Kotlin's defaults with no program).
pub(crate) fn active_params(conn: &rusqlite::Connection) -> Result<GenerationParams> {
    let text: Option<String> = conn.prepare_cached("SELECT params FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1")?
        .query_row([], |r| r.get(0)).optional()?;
    Ok(match text { Some(t) => params_from(&t)?.0, None => GenerationParams::new(0) })
}

impl Avex {
    /// The open workout (at most one), with its exercises, sets and draft.
    pub fn active_workout(&self) -> Result<Option<ActiveWorkout>> {
        let session = self.conn.prepare_cached(&format!(
            "SELECT {SESSION_COLS} FROM session WHERE finished_at IS NULL AND deleted = 0 ORDER BY started_at DESC, id DESC LIMIT 1"
        ))?.query_row([], session_row).optional()?;
        let Some(session) = session else { return Ok(None) };
        let exercises = self.exercises_of(session.id)?;
        let draft = self.conn.prepare_cached(
            "SELECT open_exercise, rest_ends_at, rest_total, rest_paused_remaining, warmup_done, minutes_left, today_swaps,
                    finished_early, fit_skipped, lifting, open_lift, rest_ends_wall
             FROM workout_draft WHERE session_id = ?1",
        )?.query_row([session.id], |r| Ok(Draft {
            open_exercise: r.get(0)?, rest_ends_at: r.get(1)?, rest_total: r.get(2)?, rest_paused_remaining: r.get(3)?,
            warmup_done: r.get(4)?, minutes_left: r.get(5)?, today_swaps: r.get(6)?, finished_early: r.get(7)?, fit_skipped: r.get(8)?,
            lifting: r.get(9)?, open_lift: r.get(10)?, rest_ends_wall: r.get(11)?,
        })).optional()?;
        Ok(Some(ActiveWorkout { session, exercises, draft }))
    }

    /// One session's exercises in order, each with its sets: two queries, grouped here.
    pub(crate) fn exercises_of(&self, session: SessionId) -> Result<Vec<LoggedExercise>> {
        let mut exercises: Vec<LoggedExercise> = self.conn.prepare_cached(&format!(
            "SELECT {EXERCISE_COLS} FROM logged_exercise WHERE session_id = ?1 AND deleted = 0 ORDER BY order_index, id",
        ))?.query_map([session], |r| exercise_row(r, 0))?.collect::<rusqlite::Result<_>>()?;
        let mut sets: BTreeMap<i64, Vec<LoggedSet>> = BTreeMap::new();
        let mut stmt = self.conn.prepare_cached(&format!(
            "SELECT ls.logged_exercise_id, {SET_COLS} FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id
             WHERE le.session_id = ?1 AND le.deleted = 0 AND ls.deleted = 0 ORDER BY ls.set_index, ls.id"
        ))?;
        for row in stmt.query_map([session], |r| Ok((r.get::<_, i64>(0)?, set_row(r, 1)?)))? {
            let (le, set) = row?;
            sets.entry(le).or_default().push(set);
        }
        // Each set's rest, the last logged for it winning.
        let mut rests: HashMap<(String, i64), i64> = HashMap::new();
        for row in self.conn.prepare_cached(
            "SELECT exercise_id, set_index, realized_seconds FROM rest_event WHERE session_id = ?1 AND deleted = 0 ORDER BY logged_at, id",
        )?.query_map([session], |r| Ok((r.get::<_, String>(0)?, r.get::<_, i64>(1)?, r.get::<_, i64>(2)?)))? {
            let (ex, i, secs) = row?;
            rests.insert((ex, i), secs);
        }
        for e in &mut exercises {
            e.sets = sets.remove(&e.id).unwrap_or_default();
            for st in &mut e.sets {
                st.rested_seconds = rests.get(&(e.exercise_id.clone(), st.set_index)).copied();
            }
        }
        Ok(exercises)
    }

    /// Many sessions' exercises, each session's in order with its sets: two queries for the lot
    /// (the ids as a JSON array through `json_each`), grouped here. Each session's list equals
    /// what `exercises_of` gives it; a session with no exercise has no entry.
    pub(crate) fn exercises_of_many(&self, sessions: &[SessionId]) -> Result<HashMap<SessionId, Vec<LoggedExercise>>> {
        let ids = serde_json::to_string(sessions).map_err(|e| AvexError::Invalid(e.to_string()))?;
        let mut out: HashMap<SessionId, Vec<LoggedExercise>> = HashMap::new();
        let mut stmt = self.conn.prepare_cached(&format!(
            "SELECT session_id, {EXERCISE_COLS} FROM logged_exercise
             WHERE session_id IN (SELECT value FROM json_each(?1)) AND deleted = 0 ORDER BY session_id, order_index, id",
        ))?;
        for row in stmt.query_map([&ids], |r| Ok((r.get::<_, i64>(0)?, exercise_row(r, 1)?)))? {
            let (s, e) = row?;
            out.entry(s).or_default().push(e);
        }
        let mut sets: BTreeMap<i64, Vec<LoggedSet>> = BTreeMap::new();
        let mut stmt = self.conn.prepare_cached(&format!(
            "SELECT ls.logged_exercise_id, {SET_COLS} FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id
             WHERE le.session_id IN (SELECT value FROM json_each(?1)) AND le.deleted = 0 AND ls.deleted = 0 ORDER BY ls.set_index, ls.id"
        ))?;
        for row in stmt.query_map([&ids], |r| Ok((r.get::<_, i64>(0)?, set_row(r, 1)?)))? {
            let (le, set) = row?;
            sets.entry(le).or_default().push(set);
        }
        for e in out.values_mut().flatten() {
            e.sets = sets.remove(&e.id).unwrap_or_default();
        }
        Ok(out)
    }

    /// The active program: its days in order, each with its slots, and the inputs it was made from.
    pub fn program(&self) -> Result<Option<Program>> {
        self.program_by(None)
    }

    /// The program with this uid (active or not), or the active one with none.
    pub(crate) fn program_by(&self, uid: Option<&str>) -> Result<Option<Program>> {
        let row = |r: &Row| Ok((r.get::<_, i64>(0)?, r.get::<_, String>(1)?, r.get::<_, i64>(2)?, r.get::<_, i64>(3)?, r.get::<_, String>(4)?));
        let head = match uid {
            None => self.conn.prepare_cached(
                "SELECT id, uid, created_at, seed, params FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1",
            )?.query_row([], row).optional()?,
            Some(uid) => self.conn.prepare_cached("SELECT id, uid, created_at, seed, params FROM program WHERE uid = ?1 AND deleted = 0")?
                .query_row([uid], row).optional()?,
        };
        let Some((id, uid, created_at, seed, params)) = head else { return Ok(None) };
        let (params, prefs) = params_from(&params)?;
        let mut days: Vec<ProgramDay> = self.conn.prepare_cached(
            "SELECT id, day_key, position, name, word, accent_hex, archetype, weekday FROM program_day
             WHERE program_id = ?1 AND deleted = 0 ORDER BY position, id",
        )?.query_map([id], |r| Ok(ProgramDay {
            id: r.get(0)?, day_key: r.get(1)?, position: r.get(2)?, name: r.get(3)?, word: r.get(4)?, accent_hex: r.get(5)?,
            archetype: r.get(6)?, weekday: r.get(7)?, slots: Vec::new(),
        }))?.collect::<rusqlite::Result<_>>()?;
        let mut slots: BTreeMap<i64, Vec<ProgramSlot>> = BTreeMap::new();
        let mut stmt = self.conn.prepare_cached(
            "SELECT ps.day_id, ps.id, ps.slot_key, ps.position, ps.exercise_id, ps.sets, ps.reps, ps.source, ps.locked, ps.cue, ps.original_exercise_id
             FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id
             WHERE pd.program_id = ?1 AND pd.deleted = 0 AND ps.deleted = 0 ORDER BY ps.position, ps.id",
        )?;
        for row in stmt.query_map([id], |r| Ok((r.get::<_, i64>(0)?, ProgramSlot {
            id: r.get(1)?, slot_key: r.get(2)?, position: r.get(3)?, exercise_id: r.get(4)?, sets: r.get(5)?, reps: r.get(6)?,
            source: r.get(7)?, locked: r.get(8)?, cue: r.get(9)?, original_exercise_id: r.get(10)?,
        })))? {
            let (day, slot) = row?;
            slots.entry(day).or_default().push(slot);
        }
        for d in &mut days {
            d.slots = slots.remove(&d.id).unwrap_or_default();
        }
        Ok(Some(Program { id, uid, created_at, seed, params, prefs, days }))
    }

    /// The last finished session that logged `exercise_id`, with its sets of that lift. With
    /// `before`, that session is skipped and only sessions started before it count (the workout in
    /// progress asks "what did I do last time").
    pub fn last_session_of(&self, exercise_id: &str, before: Option<SessionId>) -> Result<Option<LiftSession>> {
        let found = self.conn.prepare_cached(
            "SELECT s.id, s.started_at FROM logged_exercise le JOIN session s ON s.id = le.session_id
             WHERE le.exercise_id = ?1 AND le.deleted = 0 AND s.deleted = 0 AND s.finished_at IS NOT NULL
               AND (?2 IS NULL OR (s.id <> ?2 AND s.started_at <= (SELECT started_at FROM session WHERE id = ?2)))
               AND EXISTS (SELECT 1 FROM logged_set ls WHERE ls.logged_exercise_id = le.id AND ls.deleted = 0)
             ORDER BY s.started_at DESC, s.id DESC LIMIT 1",
        )?.query_row(rusqlite::params![exercise_id, before], |r| Ok((r.get::<_, i64>(0)?, r.get::<_, i64>(1)?))).optional()?;
        let Some((session, started_at)) = found else { return Ok(None) };
        let sets = self.conn.prepare_cached(&format!(
            "SELECT {SET_COLS} FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id
             WHERE le.session_id = ?1 AND le.exercise_id = ?2 AND le.deleted = 0 AND ls.deleted = 0
             ORDER BY le.order_index, ls.set_index, ls.id"
        ))?.query_map(rusqlite::params![session, exercise_id], |r| set_row(r, 0))?.collect::<rusqlite::Result<_>>()?;
        Ok(Some(LiftSession { session, started_at, sets }))
    }

    /// Every live set of a lift, oldest session first, with its session's start: what the record
    /// and e1rm rules read. The workout in progress is included.
    pub fn lift_sets(&self, exercise_id: &str) -> Result<Vec<(i64, LiftSet)>> {
        let rows = self.conn.prepare_cached(&format!(
            "SELECT s.started_at, {SET_COLS} FROM logged_exercise le JOIN session s ON s.id = le.session_id
             JOIN logged_set ls ON ls.logged_exercise_id = le.id
             WHERE le.exercise_id = ?1 AND le.deleted = 0 AND s.deleted = 0 AND ls.deleted = 0
             ORDER BY s.started_at, s.id, le.order_index, ls.set_index, ls.id"
        ))?.query_map([exercise_id], |r| Ok((r.get::<_, i64>(0)?, set_row(r, 1)?.lift())))?.collect::<rusqlite::Result<_>>()?;
        Ok(rows)
    }

    /// The owner's gear: the dumbbell rows, `plate_weight_lb` (default [`PLATE_LB`]) and
    /// `stack_plates` (unset until the owner gives it).
    pub fn gear(&self) -> Result<Gear> {
        let dumbbells_lb = self.conn.prepare_cached("SELECT weight_lb FROM dumbbell WHERE deleted = 0 ORDER BY weight_lb")?
            .query_map([], |r| r.get(0))?.collect::<rusqlite::Result<_>>()?;
        let plate_lb = self.setting("plate_weight_lb")?.and_then(|v| v.parse::<f64>().ok()).filter(|v| v.is_finite() && *v > 0.0).unwrap_or(PLATE_LB);
        let stack_plates = self.setting("stack_plates")?.and_then(|v| v.parse().ok());
        Ok(Gear { dumbbells_lb, plate_lb, stack_plates })
    }
}

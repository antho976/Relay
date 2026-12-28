//! Stage 2: what the workout screen writes between sets (RS_STORE.md, "As built: stage 2 API").
//! Each write is one transaction, an insert stamped with `now` and an update stamped relay-money's
//! way. The draft (`workout_draft`) is local: it is written without stamps or seq.

use super::plan::facts;
use super::records::stamp;
use super::write::open_session;
use super::{invalid, Avex, AvexError, Result, SessionId};
use crate::library;
use crate::rest::Effort;
use rusqlite::{params, Connection, OptionalExtension, ToSql};
use std::collections::BTreeMap;

/// Kotlin's liked/disliked sets, one value per lift.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Liking { Liked, Disliked }

impl Liking {
    pub fn code(self) -> &'static str { match self { Liking::Liked => "liked", Liking::Disliked => "disliked" } }
    pub fn from_code(c: &str) -> Option<Liking> { [Liking::Liked, Liking::Disliked].into_iter().find(|l| l.code() == c) }
}

/// One lift's `exercise_pref` row; the default when it has none.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct ExercisePref {
    /// "Always rest this long on this lift"; `None` = the rule.
    pub rest_seconds: Option<u32>,
    pub liking: Option<Liking>,
    pub pinned: bool,
    /// The cue pinned in the card header.
    pub pinned_note: String,
    /// The standing note on the lift.
    pub note: String,
}

/// Where a note goes.
#[derive(Debug, Clone, PartialEq)]
pub enum NoteTarget {
    /// The workout's note (`session.journal`).
    Session(SessionId),
    /// A lift's note for this workout (`logged_exercise.note`).
    Exercise(i64),
    /// The cue pinned in the lift's card header (`exercise_pref.pinned_note`).
    Pinned(String),
    /// The standing note on a lift (`exercise_pref.note`).
    Lift(String),
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SwapScope {
    /// This workout only (`workout_draft.today_swaps`); the program is left alone.
    Today,
    /// The slot itself (`source = 'user'`, `locked = 1`), and today too.
    EveryWeek,
}

/// The draft's JSON lists; a name outside this list is never put into SQL.
const DRAFT_LISTS: [&str; 3] = ["warmup_done", "finished_early", "fit_skipped"];

pub(crate) fn ensure_draft(conn: &Connection, s: SessionId, now: i64) -> Result<()> {
    conn.prepare_cached("INSERT OR IGNORE INTO workout_draft (session_id, updated_at) VALUES (?1, ?2)")?.execute(params![s, now])?;
    Ok(())
}

/// One of the draft's JSON lists, empty when there is no draft or the text does not read.
pub(crate) fn draft_list(conn: &Connection, s: SessionId, col: &str) -> Result<Vec<String>> {
    assert!(DRAFT_LISTS.contains(&col));
    let text: Option<String> = conn.prepare_cached(&format!("SELECT {col} FROM workout_draft WHERE session_id = ?1"))?
        .query_row([s], |r| r.get(0)).optional()?;
    Ok(text.and_then(|t| serde_json::from_str(&t).ok()).unwrap_or_default())
}

pub(crate) fn set_draft_list(conn: &Connection, s: SessionId, col: &str, list: &[String], now: i64) -> Result<()> {
    assert!(DRAFT_LISTS.contains(&col));
    ensure_draft(conn, s, now)?;
    conn.prepare_cached(&format!("UPDATE workout_draft SET {col} = ?1, updated_at = ?2 WHERE session_id = ?3"))?
        .execute(params![serde_json::to_string(list).expect("a list of strings"), now, s])?;
    Ok(())
}

/// Adds or removes one entry of a draft list.
pub(crate) fn toggle_in_list(conn: &Connection, s: SessionId, col: &str, item: &str, on: bool, now: i64) -> Result<()> {
    let mut list = draft_list(conn, s, col)?;
    list.retain(|x| x != item);
    if on { list.push(item.to_string()); }
    set_draft_list(conn, s, col, &list, now)
}

/// Today's swaps: slot key to library id.
pub(crate) fn draft_swaps(conn: &Connection, s: SessionId) -> Result<BTreeMap<String, String>> {
    let text: Option<String> = conn.prepare_cached("SELECT today_swaps FROM workout_draft WHERE session_id = ?1")?
        .query_row([s], |r| r.get(0)).optional()?;
    Ok(text.and_then(|t| serde_json::from_str(&t).ok()).unwrap_or_default())
}

pub(crate) fn set_draft_swaps(conn: &Connection, s: SessionId, swaps: &BTreeMap<String, String>, now: i64) -> Result<()> {
    ensure_draft(conn, s, now)?;
    conn.prepare_cached("UPDATE workout_draft SET today_swaps = ?1, updated_at = ?2 WHERE session_id = ?3")?
        .execute(params![serde_json::to_string(swaps).expect("a map of strings"), now, s])?;
    Ok(())
}

pub(crate) fn pref_of(conn: &Connection, exercise_id: &str) -> Result<Option<ExercisePref>> {
    Ok(conn.prepare_cached("SELECT rest_seconds, liking, pinned, pinned_note, note FROM exercise_pref WHERE exercise_id = ?1 AND deleted = 0")?
        .query_row([exercise_id], |r| Ok(ExercisePref {
            rest_seconds: r.get(0)?, liking: r.get::<_, Option<String>>(1)?.as_deref().and_then(Liking::from_code),
            pinned: r.get(2)?, pinned_note: r.get(3)?, note: r.get(4)?,
        })).optional()?)
}

/// A lift asked back into the plan is no longer one he hides ("It hurts", "I don't like it").
pub(super) fn unhide(conn: &Connection, exercise_id: &str, now: i64) -> Result<()> {
    conn.prepare_cached(&format!("UPDATE exercise_pref SET liking = NULL, {} WHERE exercise_id = ?1 AND liking = ?2", stamp("?3")))?
        .execute(params![exercise_id, Liking::Disliked.code(), now])?;
    Ok(())
}

/// Sets one column of a lift's `exercise_pref` row (uid `ex:<id>`), making the row if needed.
fn set_pref(conn: &Connection, exercise_id: &str, col: &str, value: &dyn ToSql, now: i64) -> Result<()> {
    assert!(["rest_seconds", "liking", "pinned_note", "note"].contains(&col));
    conn.prepare_cached(&format!(
        "INSERT INTO exercise_pref (uid, exercise_id, {col}, updated_at) VALUES ('ex:' || ?1, ?1, ?2, ?3)
         ON CONFLICT(exercise_id) DO UPDATE SET {col} = excluded.{col}, deleted = 0,
             updated_at = MAX(excluded.updated_at, MIN(exercise_pref.updated_at, 4000000000000000) + 1)"
    ))?.execute(params![exercise_id, value, now])?;
    Ok(())
}

/// The disliked lifts, which the swap candidates leave out.
pub(crate) fn disliked(conn: &Connection) -> Result<Vec<String>> {
    Ok(conn.prepare_cached("SELECT exercise_id FROM exercise_pref WHERE liking = 'disliked' AND deleted = 0")?
        .query_map([], |r| r.get(0))?.collect::<rusqlite::Result<_>>()?)
}

/// The workout's logged exercise for a lift, made when it has none (Kotlin `ensureLoggedExercise`:
/// a skip, a note or an added lift needs a row before any set).
pub(crate) fn ensure_logged_exercise(conn: &Connection, s: SessionId, exercise_id: &str, slot_key: Option<&str>, now: i64) -> Result<i64> {
    let existing: Option<i64> = conn.prepare_cached(
        "SELECT id FROM logged_exercise WHERE session_id = ?1 AND exercise_id = ?2 AND deleted = 0 ORDER BY order_index LIMIT 1",
    )?.query_row(params![s, exercise_id], |r| r.get(0)).optional()?;
    if let Some(le) = existing { return Ok(le); }
    let (name, unit, ..) = facts(exercise_id);
    conn.prepare_cached(
        "INSERT INTO logged_exercise (uid, session_id, exercise_id, slot_key, name, unit, order_index, updated_at)
         VALUES (?1, ?2, ?3, ?4, ?5, ?6, (SELECT IFNULL(MAX(order_index) + 1, 0) FROM logged_exercise WHERE session_id = ?2 AND deleted = 0), ?7)",
    )?.execute(params![super::new_uid(), s, exercise_id, slot_key, name, unit.code(), now])?;
    Ok(conn.last_insert_rowid())
}

/// A logged exercise that is live in a live session: its session.
fn exercise_session(conn: &Connection, le: i64) -> Result<SessionId> {
    conn.prepare_cached(
        "SELECT le.session_id FROM logged_exercise le JOIN session s ON s.id = le.session_id WHERE le.id = ?1 AND le.deleted = 0 AND s.deleted = 0",
    )?.query_row([le], |r| r.get(0)).optional()?.ok_or_else(|| AvexError::NotFound(format!("No exercise {le}")))
}

impl Avex {
    /// The whole-exercise rating (`logged_exercise.difficulty`: easy, just-right, hard, brutal), in
    /// a workout or in history; `None` clears it. Kotlin reads it (rest, effort) but its screens no
    /// longer write it; kept for the finish sheet and the workout's page.
    pub fn set_effort(&mut self, le: i64, rating: Option<Effort>, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        exercise_session(&tx, le)?;
        tx.prepare_cached(&format!("UPDATE logged_exercise SET difficulty = ?1, {} WHERE id = ?2", stamp("?3")))?
            .execute(params![rating.map(Effort::code), le, now])?;
        tx.commit()?;
        Ok(())
    }

    /// "How many more could you have done?": the answer lands as `rpe = 10 − reps left` (4 means
    /// four or more) on the exercise's last working set, as Kotlin's `EffortPrompt.rpeFor`. Returns
    /// that set's id.
    pub fn answer_reps_left(&mut self, le: i64, reps_left: u32, now: i64) -> Result<i64> {
        let tx = self.conn.transaction()?;
        exercise_session(&tx, le)?;
        let set: i64 = tx.prepare_cached(
            "SELECT id FROM logged_set WHERE logged_exercise_id = ?1 AND deleted = 0 AND IFNULL(set_type, '') <> 'warmup'
             ORDER BY set_index DESC, id DESC LIMIT 1",
        )?.query_row([le], |r| r.get(0)).optional()?.ok_or_else(|| AvexError::NotFound("No working set to rate".into()))?;
        let rpe = 10.0 - reps_left.min(4) as f64;
        tx.prepare_cached(&format!("UPDATE logged_set SET rpe = ?1, {} WHERE id = ?2", stamp("?3")))?.execute(params![rpe, set, now])?;
        tx.commit()?;
        Ok(set)
    }

    /// A set's RPE chip: 6 to 10 in halves, or `None` to clear. Records do not read RPE, so nothing
    /// is replayed.
    pub fn set_rpe(&mut self, set: i64, rpe: Option<f64>, now: i64) -> Result<()> {
        if let Some(r) = rpe {
            if !(6.0..=10.0).contains(&r) || (r * 2.0).fract() != 0.0 { return invalid("RPE is 6 to 10 in halves"); }
        }
        let tx = self.conn.transaction()?;
        let n = tx.prepare_cached(&format!(
            "UPDATE logged_set SET rpe = ?1, {} WHERE id = ?2 AND deleted = 0
               AND logged_exercise_id IN (SELECT le.id FROM logged_exercise le JOIN session s ON s.id = le.session_id WHERE le.deleted = 0 AND s.deleted = 0)",
            stamp("?3")
        ))?.execute(params![rpe, set, now])?;
        if n == 0 { return Err(AvexError::NotFound(format!("No set {set}"))); }
        tx.commit()?;
        Ok(())
    }

    /// Skip (or un-skip) a lift in the open workout, making its logged exercise if needed.
    /// Returns the logged exercise.
    pub fn skip_exercise(&mut self, s: SessionId, exercise_id: &str, slot_key: Option<&str>, skipped: bool, now: i64) -> Result<i64> {
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        let le = ensure_logged_exercise(&tx, s, exercise_id, slot_key, now)?;
        tx.prepare_cached(&format!("UPDATE logged_exercise SET skipped = ?1, {} WHERE id = ?2 AND skipped <> ?1", stamp("?3")))?
            .execute(params![skipped, le, now])?;
        tx.commit()?;
        Ok(le)
    }

    /// "Done with this exercise": the lift is filed under done (or back) for this workout. Kotlin
    /// never stored it (WearFocusHolder, in memory); here it is in the draft, so it survives a
    /// killed app and goes at finish.
    pub fn finish_exercise_early(&mut self, s: SessionId, exercise_id: &str, done: bool, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        toggle_in_list(&tx, s, "finished_early", exercise_id, done, now)?;
        tx.commit()?;
        Ok(())
    }

    /// Swaps the lift of the active program's slot `slot_key` for `to`, which must be one of
    /// the plan's swaps for the slot's lift (`GenerationParams::swap_pool`, dislikes left out) and not the lift already
    /// there. `Today` needs the open workout and writes only its draft; `EveryWeek` edits the slot
    /// (`source = 'user'`, `locked = 1`) and, with a workout open, clears any swap of the slot for
    /// today. A swap is refused once today's lift for the slot has a set (Kotlin's
    /// `SWAP_AFTER_SETS_MESSAGE`); a logged exercise with no set yet is re-keyed to `to`.
    pub fn swap(&mut self, s: Option<SessionId>, slot_key: &str, to: &str, scope: SwapScope, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        let slot: Option<(i64, String)> = tx.prepare_cached(
            "SELECT ps.id, ps.exercise_id FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id JOIN program p ON p.id = pd.program_id
             WHERE ps.slot_key = ?1 AND p.id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1) AND p.deleted = 0 AND pd.deleted = 0 AND ps.deleted = 0",
        )?.query_row([slot_key], |r| Ok((r.get(0)?, r.get(1)?))).optional()?;
        let Some((slot_id, planned)) = slot else { return Err(AvexError::NotFound(format!("No slot {slot_key}"))) };
        if let Some(s) = s { open_session(&tx, s)?; } else if scope == SwapScope::Today { return invalid("A swap for today needs a workout open"); }
        let mut swaps = match s { Some(s) => draft_swaps(&tx, s)?, None => BTreeMap::new() };
        let current = swaps.get(slot_key).cloned().unwrap_or_else(|| planned.clone());
        let Some(def) = library::by_id(&planned).or(library::by_id(&current)) else {
            return invalid(format!("{planned} is not in the library, so it has no swaps"));
        };
        let dislikes = disliked(&tx)?;
        if to == current || !super::read::active_params(&tx)?.swap_pool(def).iter().any(|d| d.id == to && !dislikes.iter().any(|x| x == d.id)) {
            return invalid(format!("{to} is not a swap for this slot"));
        }
        if let Some(s) = s {
            let le: Option<(i64, i64)> = tx.prepare_cached(
                "SELECT le.id, (SELECT COUNT(*) FROM logged_set ls WHERE ls.logged_exercise_id = le.id AND ls.deleted = 0)
                 FROM logged_exercise le WHERE le.session_id = ?1 AND le.exercise_id = ?2 AND le.deleted = 0 LIMIT 1",
            )?.query_row(params![s, current], |r| Ok((r.get(0)?, r.get(1)?))).optional()?;
            if let Some((le, sets)) = le {
                if sets > 0 { return invalid("Can't swap after logging sets. Delete this exercise's sets first."); }
                let (name, unit, ..) = facts(to);
                tx.prepare_cached(&format!("UPDATE logged_exercise SET exercise_id = ?1, name = ?2, unit = ?3, slot_key = ?4, {} WHERE id = ?5", stamp("?6")))?
                    .execute(params![to, name, unit.code(), slot_key, le, now])?;
            }
            if scope == SwapScope::Today && to != planned { swaps.insert(slot_key.into(), to.into()); } else { swaps.remove(slot_key); }
            set_draft_swaps(&tx, s, &swaps, now)?;
        }
        if scope == SwapScope::EveryWeek {
            // The lift the plan gave the slot is kept the first time it is swapped away, for "Back to".
            tx.prepare_cached(&format!(
                "UPDATE program_slot SET original_exercise_id = CASE WHEN ?1 = IFNULL(original_exercise_id, exercise_id) THEN NULL
                     ELSE IFNULL(original_exercise_id, exercise_id) END,
                 exercise_id = ?1, source = 'user', locked = 1, {} WHERE id = ?2", stamp("?3")))?
                .execute(params![to, slot_id, now])?;
        }
        tx.commit()?;
        Ok(())
    }

    /// Adds a lift from the pool to the open workout (Kotlin `addExerciseToSession`), last in order;
    /// one already in it is answered as it stands. Returns the logged exercise.
    pub fn add_exercise(&mut self, s: SessionId, exercise_id: &str, now: i64) -> Result<i64> {
        if library::by_id(exercise_id).is_none() { return invalid(format!("{exercise_id} is not in the library")); }
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        let le = ensure_logged_exercise(&tx, s, exercise_id, None, now)?;
        tx.commit()?;
        Ok(le)
    }

    /// Saves a note (blank text clears it).
    pub fn save_note(&mut self, target: &NoteTarget, text: &str, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        match target {
            NoteTarget::Session(s) => {
                let n = tx.prepare_cached(&format!("UPDATE session SET journal = ?1, {} WHERE id = ?2 AND deleted = 0", stamp("?3")))?
                    .execute(params![text, s, now])?;
                if n == 0 { return Err(AvexError::NotFound(format!("No workout {s}"))); }
            }
            NoteTarget::Exercise(le) => {
                exercise_session(&tx, *le)?;
                tx.prepare_cached(&format!("UPDATE logged_exercise SET note = ?1, {} WHERE id = ?2", stamp("?3")))?.execute(params![text, le, now])?;
            }
            NoteTarget::Pinned(id) => set_pref(&tx, id, "pinned_note", &text, now)?,
            NoteTarget::Lift(id) => set_pref(&tx, id, "note", &text, now)?,
        }
        tx.commit()?;
        Ok(())
    }

    /// Like, dislike, or neither. A disliked lift leaves the swap candidates.
    pub fn set_liking(&mut self, exercise_id: &str, liking: Option<Liking>, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        set_pref(&tx, exercise_id, "liking", &liking.map(Liking::code), now)?;
        tx.commit()?;
        Ok(())
    }

    /// "Always rest this long on this lift"; `None` clears it back to the rule.
    pub fn set_rest(&mut self, exercise_id: &str, seconds: Option<u32>, now: i64) -> Result<()> {
        if seconds.is_some_and(|s| s == 0 || s > crate::rest::MAX_REST_SECONDS) { return invalid("A rest is 1 second to an hour"); }
        let tx = self.conn.transaction()?;
        set_pref(&tx, exercise_id, "rest_seconds", &seconds, now)?;
        tx.commit()?;
        Ok(())
    }

    /// The lifts hidden ("Hide" on the swap prompt, Kotlin's disliked set), for the list that shows
    /// them again.
    pub fn hidden_lifts(&self) -> Result<Vec<String>> {
        disliked(&self.conn)
    }

    /// A lift's `exercise_pref`, the default when it has none.
    pub fn exercise_pref(&self, exercise_id: &str) -> Result<ExercisePref> {
        Ok(pref_of(&self.conn, exercise_id)?.unwrap_or_default())
    }

    /// Pause: the open sitting closes at `now` (Kotlin `closeOpenSegments`). Time paused does not
    /// count toward `active_seconds`.
    pub fn pause_workout(&mut self, s: SessionId, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        tx.prepare_cached(&format!(
            "UPDATE session_segment SET ended_at = MAX(?1, started_at), last_seen_at = ?1, {} WHERE session_id = ?2 AND ended_at IS NULL AND deleted = 0",
            stamp("?1")
        ))?.execute(params![now, s])?;
        tx.commit()?;
        Ok(())
    }

    /// "Start lifting" (and "Not today" / "Not this week"): the warm-up page is done for this
    /// workout, kept in the draft so a reopened workout does not show it again.
    pub fn complete_warmup(&mut self, s: SessionId, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        ensure_draft(&tx, s, now)?;
        tx.prepare_cached("UPDATE workout_draft SET lifting = 1, updated_at = ?1 WHERE session_id = ?2")?.execute(params![now, s])?;
        tx.commit()?;
        Ok(())
    }

    /// The lift the workout screen shows (a library id), kept in the draft so a reopened workout
    /// comes back on it; `None` lets the screen pick the first lift not done.
    pub fn set_open_lift(&mut self, s: SessionId, exercise_id: Option<&str>, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        ensure_draft(&tx, s, now)?;
        tx.prepare_cached("UPDATE workout_draft SET open_lift = ?1, updated_at = ?2 WHERE session_id = ?3")?.execute(params![exercise_id, now, s])?;
        tx.commit()?;
        Ok(())
    }

    /// The swap sheet's candidates for the active program's slot `slot_key`, in the order Kotlin's
    /// sheet lists them (the library's, best first: `swapCandidates`): the pool's lifts for the
    /// slot's muscle (for a lift kept for the lower back, the lower-back lifts:
    /// `GenerationParams::swap_pool`), without disliked lifts and without any lift the day already holds (with `s`,
    /// the open workout's effective lifts, today's swaps and added lifts included; the one being
    /// swapped is among them). Each carries its `muscle_target`, `when_to_use` and `why`.
    pub fn swap_options(&self, s: Option<SessionId>, slot_key: &str) -> Result<Vec<&'static library::ExerciseDef>> {
        let slot: Option<(String, String)> = self.conn.prepare_cached(
            "SELECT ps.exercise_id, pd.day_key FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id JOIN program p ON p.id = pd.program_id
             WHERE ps.slot_key = ?1 AND p.id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1) AND p.deleted = 0 AND pd.deleted = 0 AND ps.deleted = 0",
        )?.query_row([slot_key], |r| Ok((r.get(0)?, r.get(1)?))).optional()?;
        let Some((planned, day_key)) = slot else { return Err(AvexError::NotFound(format!("No slot {slot_key}"))) };
        let Some(def) = library::by_id(&planned) else { return Ok(Vec::new()) };
        let mut in_day: Vec<String> = self.conn.prepare_cached(
            "SELECT ps.exercise_id FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id JOIN program p ON p.id = pd.program_id
             WHERE pd.day_key = ?1 AND p.id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1) AND p.deleted = 0 AND pd.deleted = 0 AND ps.deleted = 0",
        )?.query_map([&day_key], |r| r.get(0))?.collect::<rusqlite::Result<_>>()?;
        if let Some(s) = s {
            in_day.extend(draft_swaps(&self.conn, s)?.into_values());
            in_day.extend(self.conn.prepare_cached("SELECT exercise_id FROM logged_exercise WHERE session_id = ?1 AND deleted = 0")?
                .query_map([s], |r| r.get::<_, String>(0))?.collect::<rusqlite::Result<Vec<_>>>()?);
        }
        let dislikes = disliked(&self.conn)?;
        Ok(super::read::active_params(&self.conn)?.swap_pool(def).into_iter().filter(|d| !dislikes.iter().any(|x| x == d.id) && !in_day.iter().any(|x| x == d.id)).collect())
    }

    /// The NOTE well under a lift's card: the lift's note for this workout
    /// ([`NoteTarget::Exercise`]), its logged exercise made first when it has none yet (a note
    /// before any set). Blank text clears it. Returns the logged exercise.
    pub fn save_exercise_note(&mut self, s: SessionId, exercise_id: &str, slot_key: Option<&str>, text: &str, now: i64) -> Result<i64> {
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        let le = ensure_logged_exercise(&tx, s, exercise_id, slot_key, now)?;
        tx.prepare_cached(&format!("UPDATE logged_exercise SET note = ?1, {} WHERE id = ?2 AND note <> ?1", stamp("?3")))?.execute(params![text, le, now])?;
        tx.commit()?;
        Ok(le)
    }

    /// Resume: a new sitting from `now`, unless one is already open.
    pub fn resume_workout(&mut self, s: SessionId, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        let open: i64 = tx.prepare_cached("SELECT COUNT(*) FROM session_segment WHERE session_id = ?1 AND ended_at IS NULL AND deleted = 0")?
            .query_row([s], |r| r.get(0))?;
        if open == 0 {
            tx.prepare_cached("INSERT INTO session_segment (uid, session_id, started_at, last_seen_at, updated_at) VALUES (?1, ?2, ?3, ?3, ?3)")?
                .execute(params![super::new_uid(), s, now])?;
        }
        tx.commit()?;
        Ok(())
    }
}

#[cfg(test)]
pub(crate) mod tests {
    use super::*;
    use crate::avex::write::{Load, LogSet};
    use crate::generator::{GenerationParams, Preferences};
    use crate::program::{GeneratedDay, GeneratedExercise};

    pub(crate) const DB: &str = "db-bench-press";
    pub(crate) const STACK: &str = "mwm-seated-bench-press";
    pub(crate) const FLY: &str = "db-fly";
    pub(crate) const RAISE: &str = "db-lateral-raise";

    pub(crate) fn set(session: SessionId, ex: &str, load: Load, reps: i32, at: i64) -> LogSet {
        LogSet {
            session, exercise_id: ex.into(), slot_key: None, uid: None, load, reps, rpe: None, to_failure: false,
            duration_seconds: None, assisted: false, warmup: false, completed_at: at,
        }
    }

    /// A program of one day `push`: bench 3 × 8-12, stack bench 2 × 10-12, fly 3 × 12-15, lateral raise 3 × 12-15.
    pub(crate) fn with_program(a: &mut Avex) {
        let ex = |id: &str, sets, reps: &str| GeneratedExercise { lib_id: id.into(), sets, reps: reps.into() };
        let day = GeneratedDay {
            key: "push".into(), name: "Push".into(), word: "PUSH".into(), accent_hex: "#fff".into(), archetype: "push".into(),
            exercises: vec![ex(DB, 3, "8-12"), ex(STACK, 2, "10-12"), ex(FLY, 3, "12-15"), ex(RAISE, 3, "12-15")],
        };
        a.save_program(&GenerationParams::new(3), &Preferences::default(), 1, &[day], 0).unwrap();
    }

    #[test]
    fn reps_left_lands_as_rpe_on_the_last_working_set() {
        let mut a = Avex::open_in_memory().unwrap();
        let s = a.start_workout("push", 1_000).unwrap();
        a.log_set(&set(s, DB, Load::Lb(20.0), 10, 2_000)).unwrap();
        let last = a.log_set(&set(s, DB, Load::Lb(20.0), 9, 2_001)).unwrap().set_id;
        a.log_set(&LogSet { warmup: true, ..set(s, DB, Load::Lb(10.0), 12, 2_002) }).unwrap();
        let le = a.active_workout().unwrap().unwrap().exercises[0].id;
        assert_eq!(a.answer_reps_left(le, 2, 3_000).unwrap(), last, "the warm-up after it is not asked about");
        let rpe = |a: &Avex| a.active_workout().unwrap().unwrap().exercises[0].sets.iter().map(|x| x.rpe).collect::<Vec<_>>();
        assert_eq!(rpe(&a), [None, Some(8.0), None]);
        a.answer_reps_left(le, 9, 3_001).unwrap();
        assert_eq!(rpe(&a)[1], Some(6.0), "four or more is 6");
        a.answer_reps_left(le, 0, 3_002).unwrap();
        assert_eq!(rpe(&a)[1], Some(10.0));
        a.set_rpe(last, Some(8.5), 3_003).unwrap();
        assert_eq!(rpe(&a)[1], Some(8.5));
        assert!(matches!(a.set_rpe(last, Some(8.25), 3_004), Err(AvexError::Invalid(_))));
        assert!(matches!(a.set_rpe(last, Some(5.0), 3_004), Err(AvexError::Invalid(_))));
        a.set_rpe(last, None, 3_005).unwrap();
        assert_eq!(rpe(&a)[1], None);
        a.set_effort(le, Some(Effort::Brutal), 3_006).unwrap();
        assert_eq!(a.active_workout().unwrap().unwrap().exercises[0].difficulty.as_deref(), Some("brutal"));
        a.set_effort(le, None, 3_007).unwrap();
        assert_eq!(a.active_workout().unwrap().unwrap().exercises[0].difficulty, None);
        let bare = a.add_exercise(s, FLY, 3_008).unwrap();
        assert!(matches!(a.answer_reps_left(bare, 1, 3_009), Err(AvexError::NotFound(_))), "no set to rate");
    }

    #[test]
    fn skip_unskip_and_finish_early_need_no_set_and_reads_cope() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let s = a.start_workout("push", 1_000).unwrap();
        let le = a.skip_exercise(s, FLY, Some("push-2"), true, 2_000).unwrap();
        assert_eq!(a.skip_exercise(s, FLY, Some("push-2"), true, 2_001).unwrap(), le, "one row");
        a.finish_exercise_early(s, DB, true, 2_002).unwrap();
        let day = a.day_with_targets("push").unwrap().unwrap();
        assert!(day.slots[2].skipped && day.slots[0].finished_early && !day.slots[1].skipped);
        a.skip_exercise(s, FLY, None, false, 2_003).unwrap();
        a.finish_exercise_early(s, DB, false, 2_004).unwrap();
        let day = a.day_with_targets("push").unwrap().unwrap();
        assert!(!day.slots[2].skipped && !day.slots[0].finished_early);
        // An exercise with no sets is in the workout, its export and its finish, and is no last session.
        let f = a.finish_workout(s, 3_000).unwrap();
        assert_eq!(f.set_count, 0);
        assert_eq!(a.history().unwrap().sessions[0].exercises.len(), 1);
        assert!(a.last_session_of(FLY, None).unwrap().is_none());
        assert!(matches!(a.skip_exercise(s, FLY, None, true, 4_000), Err(AvexError::Invalid(_))), "a finished workout");
    }

    #[test]
    fn a_swap_for_today_leaves_the_program_and_every_week_changes_and_locks_the_slot() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let s = a.start_workout("push", 1_000).unwrap();
        let cursor = |a: &Avex| a.program().unwrap().unwrap().days[0].slots[0].clone();
        let before = cursor(&a);
        a.swap(Some(s), "push-0", "push-up", SwapScope::Today, 2_000).unwrap();
        assert_eq!(cursor(&a), before, "the program is left alone");
        let day = a.day_with_targets("push").unwrap().unwrap();
        assert_eq!((day.slots[0].exercise_id.as_str(), day.slots[0].planned_exercise_id.as_str(), day.slots[0].swapped_today), ("push-up", DB, true));
        // Logging the swapped lift fills the slot; then the slot cannot be swapped again.
        a.log_set(&LogSet { slot_key: Some("push-0".into()), ..set(s, "push-up", Load::Bodyweight, 15, 2_100) }).unwrap();
        assert!(matches!(a.swap(Some(s), "push-0", FLY, SwapScope::Today, 2_200), Err(AvexError::Invalid(m)) if m.starts_with("Can't swap")));
        // Every week: the slot changes, user-owned and locked; today follows.
        a.swap(Some(s), "push-2", "db-pullover", SwapScope::EveryWeek, 2_300).unwrap_err(); // pullover trains back
        a.swap(Some(s), "push-2", "push-up", SwapScope::EveryWeek, 2_300).unwrap();
        let slot = a.program().unwrap().unwrap().days[0].slots[2].clone();
        assert_eq!((slot.exercise_id.as_str(), slot.source.as_str(), slot.locked), ("push-up", "user", true));
        assert!(slot.locked && slot.source == "user");
        let day = a.day_with_targets("push").unwrap().unwrap();
        assert_eq!((day.slots[2].exercise_id.as_str(), day.slots[2].swapped_today), ("push-up", false));
        // Without a workout, only every week.
        a.finish_workout(s, 3_000).unwrap();
        assert!(matches!(a.swap(None, "push-3", "db-overhead-press", SwapScope::Today, 4_000), Err(AvexError::Invalid(_))));
        a.swap(None, "push-3", "db-front-raise", SwapScope::EveryWeek, 4_000).unwrap();
        assert_eq!(a.program().unwrap().unwrap().days[0].slots[3].exercise_id, "db-front-raise");
    }

    #[test]
    fn a_swap_outside_the_candidates_is_refused() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let s = a.start_workout("push", 1_000).unwrap();
        let cursor = a.cursor().unwrap();
        for to in ["db-curl", "no-such-lift", DB, "goblet-squat"] {
            assert!(matches!(a.swap(Some(s), "push-0", to, SwapScope::Today, 2_000), Err(AvexError::Invalid(_))), "{to}");
            assert!(matches!(a.swap(Some(s), "push-0", to, SwapScope::EveryWeek, 2_000), Err(AvexError::Invalid(_))), "{to}");
        }
        // A disliked lift is no candidate.
        a.set_liking("db-fly", Some(Liking::Disliked), 2_000).unwrap();
        let cursor = cursor.max(a.cursor().unwrap());
        assert!(a.swap(Some(s), "push-0", "db-fly", SwapScope::Today, 2_100).is_err());
        assert!(matches!(a.swap(Some(s), "no-slot", "push-up", SwapScope::Today, 2_100), Err(AvexError::NotFound(_))));
        assert_eq!(a.cursor().unwrap(), cursor, "nothing written");
        // A row with no set yet is re-keyed by the swap.
        let le = a.skip_exercise(s, DB, Some("push-0"), true, 2_200).unwrap();
        a.swap(Some(s), "push-0", "push-up", SwapScope::Today, 2_300).unwrap();
        let w = a.active_workout().unwrap().unwrap();
        assert_eq!((w.exercises[0].id, w.exercises[0].exercise_id.as_str(), w.exercises[0].unit.as_str()), (le, "push-up", "bw"));
        // Swapping back to the program's lift clears today's entry.
        a.swap(Some(s), "push-0", DB, SwapScope::Today, 2_400).unwrap();
        assert_eq!(w.draft.unwrap().today_swaps, r#"{"push-0":"push-up"}"#);
        assert_eq!(a.active_workout().unwrap().unwrap().draft.unwrap().today_swaps, "{}");
    }

    #[test]
    fn an_added_lift_is_drawn_after_the_plan_and_extra_sets_are_kept() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let s = a.start_workout("push", 1_000).unwrap();
        assert!(matches!(a.add_exercise(s, "no-such-lift", 1_500), Err(AvexError::Invalid(_))));
        let le = a.add_exercise(s, "db-curl", 2_000).unwrap();
        assert_eq!(a.add_exercise(s, "db-curl", 2_001).unwrap(), le);
        for i in 0..5 { a.log_set(&set(s, DB, Load::Lb(20.0), 10, 3_000 + i)).unwrap(); }
        let day = a.day_with_targets("push").unwrap().unwrap();
        assert_eq!(day.slots.len(), 5);
        let added = &day.slots[4];
        assert_eq!((added.slot_key.as_deref(), added.exercise_id.as_str(), added.position, added.targets.len()), (None, "db-curl", 4, 3));
        assert_eq!(day.slots[0].logged.as_ref().unwrap().sets.len(), 5, "sets beyond the plan are read");
        assert_eq!(day.slots[0].targets.len(), 3);
    }

    #[test]
    fn notes_likes_and_the_saved_rest() {
        let mut a = Avex::open_in_memory().unwrap();
        let s = a.start_workout("push", 1_000).unwrap();
        a.log_set(&set(s, DB, Load::Lb(20.0), 10, 1_500)).unwrap();
        let le = a.active_workout().unwrap().unwrap().exercises[0].id;
        a.save_note(&NoteTarget::Session(s), "felt good", 2_000).unwrap();
        a.save_note(&NoteTarget::Exercise(le), "elbows in", 2_001).unwrap();
        a.save_note(&NoteTarget::Pinned(DB.into()), "3 s down", 2_002).unwrap();
        a.save_note(&NoteTarget::Lift(DB.into()), "left shoulder", 2_003).unwrap();
        a.set_liking(DB, Some(Liking::Liked), 2_004).unwrap();
        a.set_rest(DB, Some(150), 2_005).unwrap();
        let w = a.active_workout().unwrap().unwrap();
        assert_eq!((w.session.journal.as_str(), w.exercises[0].note.as_str()), ("felt good", "elbows in"));
        assert_eq!(a.exercise_pref(DB).unwrap(), ExercisePref {
            rest_seconds: Some(150), liking: Some(Liking::Liked), pinned: false, pinned_note: "3 s down".into(), note: "left shoulder".into(),
        });
        let uid: String = a.conn.query_row("SELECT uid FROM exercise_pref", [], |r| r.get(0)).unwrap();
        assert_eq!(uid, format!("ex:{DB}"));
        a.set_rest(DB, None, 2_006).unwrap();
        a.set_liking(DB, None, 2_007).unwrap();
        let p = a.exercise_pref(DB).unwrap();
        assert_eq!((p.rest_seconds, p.liking, p.note.as_str()), (None, None, "left shoulder"));
        assert!(matches!(a.set_rest(DB, Some(0), 2_008), Err(AvexError::Invalid(_))));
        assert!(matches!(a.save_note(&NoteTarget::Exercise(999), "x", 2_009), Err(AvexError::NotFound(_))));
        assert_eq!(a.exercise_pref("plank").unwrap(), ExercisePref::default());
    }

    #[test]
    fn pause_and_resume_are_sittings_and_paused_time_does_not_count() {
        let mut a = Avex::open_in_memory().unwrap();
        let s = a.start_workout("push", 0).unwrap();
        a.pause_workout(s, 600_000).unwrap();
        a.pause_workout(s, 700_000).unwrap();
        a.resume_workout(s, 3_600_000).unwrap();
        a.resume_workout(s, 3_700_000).unwrap();
        let n: i64 = a.conn.query_row("SELECT COUNT(*) FROM session_segment WHERE session_id = ?1", [s], |r| r.get(0)).unwrap();
        assert_eq!(n, 2, "a second resume opens nothing");
        let f = a.finish_workout(s, 4_200_000).unwrap();
        assert_eq!(f.active_seconds, 600 + 600);
        assert!(matches!(a.pause_workout(s, 5_000_000), Err(AvexError::Invalid(_))));
    }

    #[test]
    fn the_warm_up_done_and_the_open_lift_live_in_the_draft_until_finish() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let s = a.start_workout("push", 1_000).unwrap();
        let v = a.day_with_targets("push").unwrap().unwrap();
        assert_eq!((v.lifting, v.open_lift.clone()), (false, None));
        a.complete_warmup(s, 1_100).unwrap();
        a.set_open_lift(s, Some(FLY), 1_200).unwrap();
        let v = a.day_with_targets("push").unwrap().unwrap();
        assert_eq!((v.lifting, v.open_lift.as_deref()), (true, Some(FLY)));
        let d = a.active_workout().unwrap().unwrap().draft.unwrap();
        assert!(d.lifting && d.open_lift.as_deref() == Some(FLY));
        a.set_open_lift(s, None, 1_300).unwrap();
        assert_eq!(a.day_with_targets("push").unwrap().unwrap().open_lift, None);
        let cursor = a.cursor().unwrap();
        a.complete_warmup(s, 1_400).unwrap();
        assert_eq!(a.cursor().unwrap(), cursor, "the draft is local: nothing numbered for sync");
        a.finish_workout(s, 2_000).unwrap();
        assert!(matches!(a.complete_warmup(s, 3_000), Err(AvexError::Invalid(_))), "a finished workout");
        assert!(matches!(a.set_open_lift(s, Some(DB), 3_000), Err(AvexError::Invalid(_))));
    }

    /// With no drills of its own, the day's warm-up is Kotlin's rule (`day_warmup`); a skipped lift
    /// leaves it, and a tick by the drill's id survives a re-read.
    #[test]
    fn the_days_drills_come_by_rule_and_tick_by_their_ids() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let s = a.start_workout("push", 1_000).unwrap();
        let v = a.day_with_targets("push").unwrap().unwrap();
        let ids: Vec<&str> = v.warmup.iter().map(|w| w.uid.as_str()).collect();
        assert_eq!(ids, ["raise-upper", "scap-pushup", "arm-circles"], "the raise, then chest and shoulders round-robin");
        assert_eq!((v.warmup[0].label.as_str(), v.warmup[0].duration_hint.as_str()), ("Jumping jacks or arm swings", "60s easy"));
        a.tick_warmup(s, "scap-pushup", true, 1_100).unwrap();
        assert_eq!(a.day_with_targets("push").unwrap().unwrap().warmup_done, ["scap-pushup"]);
        a.skip_exercise(s, RAISE, Some("push-3"), true, 1_200).unwrap();
        let ids: Vec<String> = a.day_with_targets("push").unwrap().unwrap().warmup.into_iter().map(|w| w.uid).collect();
        assert_eq!(ids, ["raise-upper", "scap-pushup", "arm-swing-cross"], "the skipped shoulder lift takes its drill");
        // The owner's own drills, when the day has them, replace the rule.
        a.conn.execute("INSERT INTO warmup_item (uid, day_key, label, position, updated_at) VALUES ('w1', 'push', 'Band pull-aparts', 0, 1)", []).unwrap();
        let w = a.day_with_targets("push").unwrap().unwrap().warmup;
        assert_eq!((w.len(), w[0].uid.as_str()), (1, "w1"));
    }

    #[test]
    fn a_restored_set_comes_back_at_its_place_and_its_record_is_replayed() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let s = a.start_workout("push", 1_000).unwrap();
        let ids: Vec<i64> = [(20.0, 10), (20.0, 12), (10.0, 15)].iter().enumerate()
            .map(|(i, (w, r))| a.log_set(&set(s, DB, Load::Lb(*w), *r, 1_100 + i as i64)).unwrap().set_id).collect();
        let reps = |a: &Avex| a.active_workout().unwrap().unwrap().exercises[0].sets.iter().map(|x| (x.id, x.set_index, x.reps, x.is_pr)).collect::<Vec<_>>();
        let before = reps(&a);
        a.delete_set(ids[1], 2_000).unwrap();
        assert_eq!(reps(&a).iter().map(|x| x.1).collect::<Vec<_>>(), [0, 1]);
        a.restore_set(ids[1], 2_100).unwrap();
        assert_eq!(reps(&a), before, "the same row at its place, its record flag back");
        a.restore_set(ids[1], 2_200).unwrap();
        assert_eq!(reps(&a), before, "a live set is answered as it stands");
        // The first set back, after a later one was logged.
        a.delete_set(ids[0], 3_000).unwrap();
        let late = a.log_set(&set(s, DB, Load::Lb(10.0), 8, 3_100)).unwrap().set_id;
        a.restore_set(ids[0], 3_200).unwrap();
        assert_eq!(reps(&a).iter().map(|x| (x.0, x.1)).collect::<Vec<_>>(), [(ids[0], 0), (ids[1], 1), (ids[2], 2), (late, 3)]);
        let f = a.finish_workout(s, 4_000).unwrap();
        assert_eq!(f.set_count, 4, "the totals count it");
        assert!(matches!(a.restore_set(999, 5_000), Err(AvexError::NotFound(_))));
    }

    #[test]
    fn the_swap_sheet_lists_the_muscles_pool_in_library_order_without_the_day_or_dislikes() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let chest: Vec<&str> = library::for_muscle(crate::library::MuscleGroup::Chest).map(|d| d.id).collect();
        let want: Vec<&str> = chest.iter().copied().filter(|id| ![DB, STACK, FLY].contains(id)).collect();
        assert!(want.contains(&"push-up"));
        let ids = |v: Vec<&'static library::ExerciseDef>| v.into_iter().map(|d| d.id).collect::<Vec<_>>();
        assert_eq!(ids(a.swap_options(None, "push-0").unwrap()), want);
        a.set_liking("push-up", Some(Liking::Disliked), 1_000).unwrap();
        let s = a.start_workout("push", 1_100).unwrap();
        assert!(!ids(a.swap_options(Some(s), "push-0").unwrap()).contains(&"push-up"), "a disliked lift is left out");
        a.set_liking("push-up", None, 1_200).unwrap();
        a.swap(Some(s), "push-2", "push-up", SwapScope::Today, 1_300).unwrap();
        assert!(!ids(a.swap_options(Some(s), "push-0").unwrap()).contains(&"push-up"), "today's swap is in the day");
        let first = a.swap_options(Some(s), "push-0").unwrap();
        assert!(first.iter().all(|d| d.muscle == crate::library::MuscleGroup::Chest));
        assert!(matches!(a.swap_options(None, "nope"), Err(AvexError::NotFound(_))));
    }

    #[test]
    fn a_lifts_note_before_any_set_makes_its_exercise() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let s = a.start_workout("push", 1_000).unwrap();
        let le = a.save_exercise_note(s, FLY, Some("push-2"), "slow on the way down", 1_100).unwrap();
        let v = a.day_with_targets("push").unwrap().unwrap();
        let fly = v.slots.iter().find(|x| x.exercise_id == FLY).unwrap();
        assert_eq!(fly.logged.as_ref().map(|l| (l.id, l.note.as_str(), l.sets.len())), Some((le, "slow on the way down", 0)));
        assert_eq!(a.save_exercise_note(s, FLY, Some("push-2"), "", 1_200).unwrap(), le, "the same exercise, cleared");
        assert_eq!(a.active_workout().unwrap().unwrap().exercises[0].note, "");
        a.finish_workout(s, 2_000).unwrap();
        assert!(a.save_exercise_note(s, FLY, None, "x", 3_000).is_err());
    }
}

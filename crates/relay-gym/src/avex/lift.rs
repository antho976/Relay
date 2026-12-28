//! Stage 2d reads and writes (RS_STORE.md, "As built: stage 2d"): one lift's sessions for its
//! chart sheet, and "Back to <lift>" on a slot swapped for every week.

use super::read::SessionRow;
use super::records::stamp;
use super::workout::{draft_swaps, set_draft_swaps};
use super::write::open_session;
use super::{Avex, AvexError, Result, SessionId};
use rusqlite::{params, OptionalExtension};

/// One finished session of a lift, as the chart sheet reads it (Kotlin `ExerciseSessionPoint`).
#[derive(Debug, Clone, PartialEq)]
pub struct LiftPoint {
    pub session: SessionId,
    pub started_at: i64,
    /// Kotlin `sessionDurationMinutes`: active seconds, else finish − start; `None` for neither.
    pub duration_min: Option<i64>,
    /// Σ weight × reps of the lift's sets in the session, timed holds left out.
    pub volume_lb: f64,
    /// The heaviest set's weight; `None` when no set carried one (bodyweight).
    pub top_weight_lb: Option<f64>,
}

impl Avex {
    /// What a set of this lift has to beat to be a record, for the workout card's "PR at 9 reps":
    /// the heaviest working strength set at each rep count over every live set of the lift, the
    /// open workout's own included (`crate::records::frontier`'s shape, `reps_for_pr`'s input).
    /// `None` when the lift has no set in any other session than `open`: the first time on a lift
    /// has nothing to beat (`crate::records::pr_flags`), so nothing is hinted.
    pub fn pr_frontier(&self, exercise_id: &str, open: Option<super::SessionId>) -> Result<Option<Vec<(i32, f64)>>> {
        let before: bool = self.conn.prepare_cached(
            "SELECT EXISTS(SELECT 1 FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id
                           JOIN session s ON s.id = le.session_id
                           WHERE le.exercise_id = ?1 AND s.id IS NOT ?2 AND s.deleted = 0 AND le.deleted = 0 AND ls.deleted = 0)",
        )?.query_row(params![exercise_id, open], |r| r.get(0))?;
        if !before {
            return Ok(None);
        }
        let rows = self.conn.prepare_cached(
            "SELECT ls.reps, MAX(ls.weight_lb)
             FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id JOIN session s ON s.id = le.session_id
             WHERE le.exercise_id = ?1 AND s.deleted = 0 AND le.deleted = 0 AND ls.deleted = 0
               AND ls.weight_lb IS NOT NULL AND ls.is_assisted = 0 AND ls.duration_seconds IS NULL
             GROUP BY ls.reps ORDER BY ls.reps",
        )?.query_map([exercise_id], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
        Ok(Some(rows))
    }

    /// The lift's finished, tracked sessions, newest first, at most `limit` (Kotlin
    /// `sessionAggregatesForExercise`, limit 8 on the day screen). Timed holds are left out of both
    /// the volume and the top weight, as there; warm-ups count, as there.
    pub fn lift_history(&self, exercise_id: &str, limit: usize) -> Result<Vec<LiftPoint>> {
        let rows = self.conn.prepare_cached(
            "SELECT s.id, s.started_at, s.finished_at, s.active_seconds,
                    COALESCE(SUM(IFNULL(ls.weight_lb, 0) * ls.reps), 0), MAX(ls.weight_lb)
             FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id JOIN session s ON s.id = le.session_id
             WHERE le.exercise_id = ?1 AND s.finished_at IS NOT NULL AND s.is_untracked = 0
               AND s.deleted = 0 AND le.deleted = 0 AND ls.deleted = 0 AND ls.duration_seconds IS NULL
             GROUP BY s.id ORDER BY s.started_at DESC, s.id DESC LIMIT ?2",
        )?.query_map(params![exercise_id, limit as i64], |r| {
            let (started_at, finished_at, active): (i64, Option<i64>, i64) = (r.get(1)?, r.get(2)?, r.get(3)?);
            Ok(LiftPoint {
                session: r.get(0)?, started_at,
                duration_min: super::history::duration_minutes(&SessionRow {
                    id: 0, uid: String::new(), day_key: String::new(), started_at, finished_at, active_seconds: active,
                    total_volume_lb: 0.0, pr_count: 0, set_count: 0, session_type: String::new(), intensity: String::new(),
                    is_untracked: false, journal: String::new(),
                }),
                volume_lb: r.get(4)?, top_weight_lb: r.get(5)?,
            })
        })?.collect::<rusqlite::Result<_>>()?;
        Ok(rows)
    }

    /// "Back to <lift>" (Kotlin `clearPersistentSwap`): the slot takes back the lift the plan gave
    /// it, unlocked and the coach's again, and forgets the original. With a workout open, today's
    /// swap of the slot goes and a logged exercise for it with no set yet is re-keyed back (Kotlin
    /// `revertSwapToSlotIfEmpty`); one with sets keeps them. A slot never swapped is `Invalid`.
    pub fn restore_slot(&mut self, s: Option<SessionId>, slot_key: &str, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        let slot: Option<(i64, String, Option<String>)> = tx.prepare_cached(
            "SELECT ps.id, ps.exercise_id, ps.original_exercise_id FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id
             JOIN program p ON p.id = pd.program_id
             WHERE ps.slot_key = ?1 AND p.id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1) AND p.deleted = 0 AND pd.deleted = 0 AND ps.deleted = 0",
        )?.query_row([slot_key], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?))).optional()?;
        let Some((slot_id, current, original)) = slot else { return Err(AvexError::NotFound(format!("No slot {slot_key}"))) };
        let Some(original) = original else { return super::invalid("This slot holds the lift the plan gave it") };
        if let Some(s) = s {
            open_session(&tx, s)?;
            let mut swaps = draft_swaps(&tx, s)?;
            let today = swaps.remove(slot_key).unwrap_or_else(|| current.clone());
            set_draft_swaps(&tx, s, &swaps, now)?;
            let le: Option<(i64, i64)> = tx.prepare_cached(
                "SELECT le.id, (SELECT COUNT(*) FROM logged_set ls WHERE ls.logged_exercise_id = le.id AND ls.deleted = 0)
                 FROM logged_exercise le WHERE le.session_id = ?1 AND le.exercise_id = ?2 AND le.deleted = 0 LIMIT 1",
            )?.query_row(params![s, today], |r| Ok((r.get(0)?, r.get(1)?))).optional()?;
            if let Some((le, 0)) = le {
                let (name, unit, ..) = super::plan::facts(&original);
                tx.prepare_cached(&format!("UPDATE logged_exercise SET exercise_id = ?1, name = ?2, unit = ?3, slot_key = ?4, {} WHERE id = ?5", stamp("?6")))?
                    .execute(params![original, name, unit.code(), slot_key, le, now])?;
            }
        }
        tx.prepare_cached(&format!(
            "UPDATE program_slot SET exercise_id = ?1, original_exercise_id = NULL, source = 'coach', locked = 0, {} WHERE id = ?2", stamp("?3")))?
            .execute(params![original, slot_id, now])?;
        super::workout::unhide(&tx, &original, now)?;
        tx.commit()?;
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::super::{Load, LogSet, SwapScope};
    use super::*;
    use crate::generator::{self, GenerationParams, Preferences};

    fn program(a: &mut Avex) -> Vec<crate::program::GeneratedDay> {
        let params = GenerationParams::new(3);
        let made = generator::generate(&params, &a.gear().unwrap(), &Preferences::default(), 7);
        a.save_program(&params, &Preferences::default(), 7, &made, 1).unwrap();
        made
    }

    fn log(a: &mut Avex, s: SessionId, ex: &str, slot: Option<&str>, load: Load, reps: i32, at: i64) {
        a.log_set(&LogSet {
            session: s, exercise_id: ex.into(), slot_key: slot.map(Into::into), uid: None, load, reps, rpe: None, to_failure: false,
            duration_seconds: None, assisted: false, warmup: false, completed_at: at,
        }).unwrap();
    }

    #[test]
    fn a_lifts_history_is_its_finished_sessions_newest_first() {
        let mut a = Avex::open_in_memory().unwrap();
        let made = program(&mut a);
        let day = &made[0].key;
        let s1 = a.start_workout(day, 1_000_000).unwrap();
        log(&mut a, s1, "db-bench-press", None, Load::Lb(20.0), 10, 1_100_000);
        log(&mut a, s1, "db-bench-press", None, Load::Lb(20.0), 8, 1_200_000);
        a.finish_workout(s1, 1_000_000 + 52 * 60_000).unwrap();
        let s2 = a.start_workout(day, 9_000_000).unwrap();
        log(&mut a, s2, "db-bench-press", None, Load::Lb(10.0), 12, 9_100_000);
        // The workout in progress is not history.
        assert_eq!(a.lift_history("db-bench-press", 8).unwrap().len(), 1);
        a.finish_workout(s2, 9_000_000 + 30 * 60_000).unwrap();
        let h = a.lift_history("db-bench-press", 8).unwrap();
        assert_eq!(h.len(), 2);
        assert_eq!((h[0].session, h[0].volume_lb, h[0].top_weight_lb), (s2, 120.0, Some(10.0)));
        assert_eq!((h[1].session, h[1].volume_lb, h[1].top_weight_lb), (s1, 360.0, Some(20.0)));
        assert_eq!(h[1].duration_min, Some(52));
        assert_eq!(a.lift_history("db-bench-press", 1).unwrap().len(), 1);
        assert!(a.lift_history("db-fly", 8).unwrap().is_empty());
    }

    #[test]
    fn back_to_restores_the_slot_and_forgets_the_original() {
        let mut a = Avex::open_in_memory().unwrap();
        program(&mut a);
        let p = a.program().unwrap().unwrap();
        let slot = p.days[0].slots[0].clone();
        assert_eq!(slot.original_exercise_id, None);
        let to = a.swap_options(None, &slot.slot_key).unwrap()[0].id;
        a.swap(None, &slot.slot_key, to, SwapScope::EveryWeek, 10).unwrap();
        let after = |a: &Avex| a.program().unwrap().unwrap().days[0].slots[0].clone();
        assert_eq!((after(&a).exercise_id.as_str(), after(&a).original_exercise_id.as_deref()), (to, Some(slot.exercise_id.as_str())));
        // A second swap keeps the first original.
        let to2 = a.swap_options(None, &slot.slot_key).unwrap().into_iter().find(|d| d.id != slot.exercise_id).unwrap().id;
        a.swap(None, &slot.slot_key, to2, SwapScope::EveryWeek, 11).unwrap();
        assert_eq!(after(&a).original_exercise_id.as_deref(), Some(slot.exercise_id.as_str()));
        // With a workout open, the empty logged exercise follows the slot back.
        let s = a.start_workout(&p.days[0].day_key, 20).unwrap();
        a.skip_exercise(s, to2, Some(&slot.slot_key), false, 21).unwrap();
        a.restore_slot(Some(s), &slot.slot_key, 30).unwrap();
        let back = after(&a);
        assert_eq!((back.exercise_id.as_str(), back.original_exercise_id, back.locked), (slot.exercise_id.as_str(), None, false));
        let w = a.active_workout().unwrap().unwrap();
        assert!(w.exercises.iter().all(|e| e.exercise_id != to2));
        let view = a.day_with_targets(&p.days[0].day_key).unwrap().unwrap();
        assert_eq!((view.slots[0].exercise_id.as_str(), view.slots[0].original.as_deref()), (slot.exercise_id.as_str(), None));
        assert!(matches!(a.restore_slot(Some(s), &slot.slot_key, 40), Err(AvexError::Invalid(_))));
    }

    #[test]
    fn swapping_back_to_the_plans_lift_by_hand_clears_the_original() {
        let mut a = Avex::open_in_memory().unwrap();
        program(&mut a);
        let slot = a.program().unwrap().unwrap().days[0].slots[0].clone();
        let to = a.swap_options(None, &slot.slot_key).unwrap()[0].id;
        a.swap(None, &slot.slot_key, to, SwapScope::EveryWeek, 10).unwrap();
        a.swap(None, &slot.slot_key, &slot.exercise_id, SwapScope::EveryWeek, 11).unwrap();
        assert_eq!(a.program().unwrap().unwrap().days[0].slots[0].original_exercise_id, None);
    }
}

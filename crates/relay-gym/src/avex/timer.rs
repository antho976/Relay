//! Stage 2: the clock side of a workout (RS_STORE.md, "As built: stage 2 API"): the rest timer kept
//! in the draft, rests logged when they end, the rest prescribed for the next set, the warm-up's
//! ticks and "not today / not this week", and the "I have N minutes" fit.

use super::records::stamp;
use super::workout::{draft_list, ensure_draft, ensure_logged_exercise, pref_of, set_draft_list, toggle_in_list};
use super::write::open_session;
use super::{invalid, Avex, AvexError, Result, SessionId};
use crate::library;
use crate::program::ExercisePlan;
use crate::rest::{self, Clocks, Effort, PerformedSet, RestEvent, RestPrescription, RestSettings, RestTimer, RestTuning};
use crate::session::{exercise_seconds, is_compound};
use rusqlite::{params, OptionalExtension};

/// A set's (rpe, difficulty tag, reps, weight) as the rest rule reads them.
type LastSet = (Option<f64>, Option<String>, i32, Option<f64>);

/// How a rest ended (`rest_event.ended_by`, Kotlin's codes in `closeOpenRestEvent`).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum RestEnd { NextSet, Expired, Skipped }

impl RestEnd {
    pub fn code(self) -> &'static str { match self { RestEnd::NextSet => "next_set", RestEnd::Expired => "expired", RestEnd::Skipped => "skipped" } }
}

/// A rest that just ended. Kotlin drops a light set's rest and one of no length; so does the caller
/// here for a light one, and [`Avex::log_rest`] refuses one of no length.
#[derive(Debug, Clone, PartialEq)]
pub struct NewRest {
    pub session: SessionId,
    pub exercise_id: String,
    pub set_index: i64,
    pub planned_seconds: i64,
    pub realized_seconds: i64,
    pub ended_by: RestEnd,
    pub seconds_added: i64,
    /// When it ended, ms; also the stamp.
    pub logged_at: i64,
}

/// "Not today" or "Not this week" on the warm-up.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum WarmupOff { Today, ThisWeek }

/// Kotlin `DisableWarmupToday` / `DisableWarmupWeek`: the start of tomorrow, or of next Monday, in
/// the owner's time zone.
pub fn warmup_off_until(now_ms: i64, tz: &jiff::tz::TimeZone, off: WarmupOff) -> i64 {
    let today = jiff::Timestamp::from_millisecond(now_ms).map(|t| t.to_zoned(tz.clone()).date()).unwrap_or_default();
    let days = match off {
        WarmupOff::Today => 1,
        // Kotlin `TemporalAdjusters.next(MONDAY)`: on a Monday, the one after.
        WarmupOff::ThisWeek => 7 - today.weekday().to_monday_zero_offset() as i64,
    };
    today.checked_add(jiff::Span::new().days(days)).ok()
        .and_then(|d| d.to_zoned(tz.clone()).ok()).map_or(now_ms, |z| z.timestamp().as_millisecond())
}

/// The setting "not today / not this week" writes.
pub const WARMUP_OFF_KEY: &str = "warmup_disabled_until_ms";

/// One lift still to do, priced for [`fit_to_time`] (Kotlin `SessionAdaptor.TimedExercise`).
#[derive(Debug, Clone, PartialEq)]
pub struct TimedExercise {
    pub id: String,
    pub remaining_sets: u32,
    pub rest_seconds: u32,
    pub compound: bool,
    /// Sets are already logged against it, so it is never the one cut.
    pub started: bool,
}

/// Kotlin `SessionAdaptor.MIN_EXERCISES`: a fit keeps at least this many.
pub const MIN_FIT_EXERCISES: usize = 2;

/// Kotlin `SessionAdaptor.fitToTime`: keeps anything started, then compounds, then the rest in the
/// day's order, while it fits in `minutes` (never fewer than [`MIN_FIT_EXERCISES`]). Returns the
/// ids dropped, in the day's order: accessories go first.
pub fn fit_to_time(exercises: &[TimedExercise], minutes: u32) -> Vec<String> {
    let budget = minutes as u64 * 60;
    let mut ranked: Vec<(usize, &TimedExercise)> = exercises.iter().enumerate().collect();
    ranked.sort_by_key(|(i, e)| (!e.started, !e.compound, *i));
    let mut keep = std::collections::HashSet::new();
    let mut used = 0u64;
    for (_, e) in ranked {
        let cost = exercise_seconds(e.remaining_sets, e.rest_seconds) as u64;
        let must = e.started || keep.len() < MIN_FIT_EXERCISES;
        if !must && used + cost > budget { continue; }
        keep.insert(e.id.as_str());
        used += cost;
    }
    exercises.iter().filter(|e| !keep.contains(e.id.as_str())).map(|e| e.id.clone()).collect()
}

/// What a fit did: the minutes asked for and the lifts it skipped.
#[derive(Debug, Clone, PartialEq)]
pub struct TimeFit {
    pub minutes: u32,
    pub skipped: Vec<String>,
}

fn plan_of(exercise_id: &str, sets: u32, reps: &str) -> Option<ExercisePlan> {
    library::by_id(exercise_id).map(|d| ExercisePlan::from_def(d, sets, reps))
}

impl Avex {
    /// Keeps the rest timer in the draft (`rest_ends_at`, `rest_total`, `rest_paused_remaining`:
    /// [`RestTimer`]'s own fields), so a killed app comes back mid-rest; `None` clears it. It keeps
    /// no wall-clock end (`rest_ends_wall` is cleared): the app saves through
    /// [`Self::save_rest_timer`].
    pub fn set_rest_timer(&mut self, s: SessionId, timer: Option<&RestTimer>, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        ensure_draft(&tx, s, now)?;
        tx.prepare_cached("UPDATE workout_draft SET rest_ends_at = ?1, rest_total = ?2, rest_paused_remaining = ?3, rest_ends_wall = NULL, updated_at = ?4 WHERE session_id = ?5")?
            .execute(params![timer.map(|t| t.end_at_ms), timer.map(|t| t.total_seconds), timer.and_then(|t| t.paused_remaining), now, s])?;
        tx.commit()?;
        Ok(())
    }

    /// The rest timer the draft holds for `s`.
    pub fn rest_timer(&self, s: SessionId) -> Result<Option<RestTimer>> {
        let row: Option<(Option<i64>, Option<i64>, Option<i64>)> = self.conn.prepare_cached(
            "SELECT rest_ends_at, rest_total, rest_paused_remaining FROM workout_draft WHERE session_id = ?1",
        )?.query_row([s], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?))).optional()?;
        Ok(row.and_then(|(end, total, paused)| Some(RestTimer {
            total_seconds: u32::try_from(total?).ok()?, end_at_ms: end?, paused_remaining: paused.and_then(|p| u32::try_from(p).ok()),
        })))
    }

    /// [`Self::set_rest_timer`] for the app: `timer`'s end is on the boot clock ([`Clocks`]), and
    /// a running rest also keeps its end on the wall clock (`rest_ends_wall`, migration 5), so it
    /// can be read back after a reboot ([`Self::rest_timer_now`]).
    pub fn save_rest_timer(&mut self, s: SessionId, timer: Option<&RestTimer>, at: Clocks, now: i64) -> Result<()> {
        let wall = timer.filter(|t| !t.is_paused()).map(|t| t.ends_wall(at));
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        ensure_draft(&tx, s, now)?;
        tx.prepare_cached("UPDATE workout_draft SET rest_ends_at = ?1, rest_total = ?2, rest_paused_remaining = ?3, rest_ends_wall = ?4, updated_at = ?5 WHERE session_id = ?6")?
            .execute(params![timer.map(|t| t.end_at_ms), timer.map(|t| t.total_seconds), timer.and_then(|t| t.paused_remaining), wall, now, s])?;
        tx.commit()?;
        Ok(())
    }

    /// The draft's rest put on this boot's clock ([`RestTimer::reclock`]): the same end on the
    /// same boot; after a reboot or a wall clock set, the time left by the wall clock, never more
    /// than the total.
    pub fn rest_timer_now(&self, s: SessionId, at: Clocks) -> Result<Option<RestTimer>> {
        let wall: Option<i64> = self.conn.prepare_cached("SELECT rest_ends_wall FROM workout_draft WHERE session_id = ?1")?
            .query_row([s], |r| r.get(0)).optional()?.flatten();
        Ok(self.rest_timer(s)?.map(|t| t.reclock(wall, at)))
    }

    /// Logs a rest when it ends (`rest_event`), what the learned pace reads. Returns its id.
    pub fn log_rest(&mut self, e: &NewRest) -> Result<i64> {
        if e.realized_seconds <= 0 || e.planned_seconds < 0 { return invalid("A rest lasts more than zero seconds"); }
        let tx = self.conn.transaction()?;
        open_session(&tx, e.session)?;
        tx.prepare_cached(
            "INSERT INTO rest_event (uid, session_id, exercise_id, set_index, planned_seconds, realized_seconds, ended_by, seconds_added, logged_at, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?9)",
        )?.execute(params![super::new_uid(), e.session, e.exercise_id, e.set_index, e.planned_seconds, e.realized_seconds, e.ended_by.code(), e.seconds_added, e.logged_at])?;
        let id = tx.last_insert_rowid();
        tx.commit()?;
        Ok(id)
    }

    /// The rest rule's inputs: the bases from `rest_compound_seconds` / `rest_isolation_seconds`
    /// (else the rule's), and the pace learned from the last 200 rests (Kotlin `recentRestEvents`).
    pub fn rest_inputs(&self) -> Result<(RestSettings, RestTuning)> {
        let mut s = RestSettings::default();
        let base = |k: &str| -> Result<Option<u32>> { Ok(self.setting(k)?.and_then(|v| v.parse().ok()).filter(|v| *v > 0)) };
        if let Some(v) = base("rest_compound_seconds")? { s.compound_base = v; }
        if let Some(v) = base("rest_isolation_seconds")? { s.isolation_base = v; }
        let events: Vec<RestEvent> = self.conn.prepare_cached(
            "SELECT exercise_id, realized_seconds FROM rest_event WHERE deleted = 0 ORDER BY logged_at DESC, id DESC LIMIT 200",
        )?.query_map([], |r| Ok(RestEvent { exercise_id: r.get(0)?, realized_seconds: r.get(1)? }))?.collect::<rusqlite::Result<_>>()?;
        let samples = rest::samples(&events, &s, |id| library::by_id(id).map(|d| ExercisePlan::from_def(d, d.default_sets, d.default_reps)));
        let tuning = rest::tuning(&samples, &s);
        Ok((s, tuning))
    }

    /// The rest after the set just logged on `exercise_id` in workout `s`, by `rest::rest_for`: the
    /// saved rest wins; else the base for the slot's plan (the heavy bonus reads its reps), bent by
    /// the learned pace, capped for a light set (against the heavier of today's and last time's
    /// heaviest), then moved by the set's effort (its RPE, else its easy/hard tag, else the
    /// exercise's rating). With no set yet it is the plain prescription.
    pub fn rest_for_next_set(&self, s: SessionId, exercise_id: &str) -> Result<RestPrescription> {
        let (settings, tuning) = self.rest_inputs()?;
        let saved = pref_of(&self.conn, exercise_id)?.and_then(|p| p.rest_seconds);
        let row: Option<(i64, Option<String>, Option<String>)> = self.conn.prepare_cached(
            "SELECT id, slot_key, difficulty FROM logged_exercise WHERE session_id = ?1 AND exercise_id = ?2 AND deleted = 0 ORDER BY order_index LIMIT 1",
        )?.query_row(params![s, exercise_id], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?))).optional()?;
        let slot: Option<(u32, String)> = match row.as_ref().and_then(|r| r.1.clone()) {
            Some(key) => self.conn.prepare_cached(
                "SELECT ps.sets, ps.reps FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id JOIN program p ON p.id = pd.program_id
                 WHERE ps.slot_key = ?1 AND p.id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1) AND p.deleted = 0 AND pd.deleted = 0 AND ps.deleted = 0",
            )?.query_row([key], |r| Ok((r.get(0)?, r.get(1)?))).optional()?,
            None => None,
        };
        let def = library::by_id(exercise_id).ok_or_else(|| AvexError::Invalid(format!("{exercise_id} is not in the library")))?;
        let (sets, reps) = slot.unwrap_or((def.default_sets, def.default_reps.into()));
        let plan = plan_of(exercise_id, sets, &reps).expect("in the library");
        let (mut effort, mut performed) = (None, None);
        if let Some((le, _, rating)) = row {
            let last: Option<LastSet> = self.conn.prepare_cached(
                "SELECT rpe, difficulty_tag, reps, weight_lb FROM logged_set WHERE logged_exercise_id = ?1 AND deleted = 0
                 ORDER BY set_index DESC, id DESC LIMIT 1",
            )?.query_row([le], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?))).optional()?;
            if let Some((rpe, tag, reps, weight)) = last {
                let rated = rating.as_deref().and_then(|c| [Effort::Easy, Effort::JustRight, Effort::Hard, Effort::Brutal].into_iter().find(|e| e.code() == c));
                effort = rest::effort_for_set(rpe, tag.as_deref(), rated);
                let today: Option<f64> = self.conn.prepare_cached(
                    "SELECT MAX(weight_lb) FROM logged_set WHERE logged_exercise_id = ?1 AND deleted = 0 AND IFNULL(set_type, '') <> 'warmup'",
                )?.query_row([le], |r| r.get(0))?;
                let before = self.last_session_of(exercise_id, Some(s))?
                    .and_then(|l| l.sets.iter().filter(|x| !x.is_warmup()).filter_map(|x| x.weight_lb).max_by(f64::total_cmp));
                let reference = [today, before].into_iter().flatten().max_by(f64::total_cmp);
                performed = Some(PerformedSet { reps: u32::try_from(reps).ok(), weight_lb: weight, reference_weight_lb: reference });
            }
        }
        Ok(rest::rest_for(&plan, effort, saved, &tuning, &settings, performed.as_ref()))
    }

    /// Ticks (or unticks) a warm-up drill, by its `warmup_item` uid.
    pub fn tick_warmup(&mut self, s: SessionId, item: &str, done: bool, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        toggle_in_list(&tx, s, "warmup_done", item, done, now)?;
        tx.commit()?;
        Ok(())
    }

    /// "Not today" / "Not this week": the warm-up is off until `until_ms` ([`warmup_off_until`]).
    pub fn disable_warmup(&mut self, until_ms: i64, now: i64) -> Result<()> {
        self.set_setting(WARMUP_OFF_KEY, &until_ms.to_string(), now)
    }

    /// Whether the warm-up is off at `now`.
    pub fn warmup_off(&self, now: i64) -> Result<bool> {
        Ok(self.setting(WARMUP_OFF_KEY)?.and_then(|v| v.parse::<i64>().ok()).is_some_and(|until| now < until))
    }

    /// "I have N minutes": first undoes the last fit, then skips what of the remaining work does not
    /// fit ([`fit_to_time`]), each through the ordinary skip, and keeps the minutes and the skipped
    /// lifts in the draft for [`Avex::undo_time_fit`]. A lift is remaining unless skipped, done
    /// early or at its planned sets; it costs its sets left at the plain rest.
    pub fn fit_workout_to_time(&mut self, s: SessionId, minutes: u32, now: i64) -> Result<TimeFit> {
        open_session(&self.conn, s)?;
        let day_key: String = self.conn.prepare_cached("SELECT day_key FROM session WHERE id = ?1")?.query_row([s], |r| r.get(0))?;
        let Some(day) = self.day_with_targets(&day_key)? else { return invalid("This workout's day is not in the program") };
        let previous = draft_list(&self.conn, s, "fit_skipped")?;
        let (settings, tuning) = self.rest_inputs()?;
        let mut remaining = Vec::new();
        for c in &day.slots {
            let skipped = c.skipped && !previous.contains(&c.exercise_id);
            let logged = c.logged.as_ref().map_or(0, |l| l.sets.len()) as u32;
            if skipped || c.finished_early || logged >= c.sets { continue; }
            let Some(plan) = plan_of(&c.exercise_id, c.sets, &c.reps) else { continue };
            remaining.push(TimedExercise {
                id: c.exercise_id.clone(), remaining_sets: c.sets.saturating_sub(logged).max(1),
                rest_seconds: rest::rest_for(&plan, None, c.pref.rest_seconds, &tuning, &settings, None).seconds,
                compound: is_compound(&plan), started: logged > 0,
            });
        }
        let drop = fit_to_time(&remaining, minutes);
        let tx = self.conn.transaction()?;
        unskip(&tx, s, &previous, now)?;
        let slot_of = |id: &str| day.slots.iter().find(|c| c.exercise_id == id).and_then(|c| c.slot_key.clone());
        let mut skipped = Vec::new();
        for id in &drop {
            let le = ensure_logged_exercise(&tx, s, id, slot_of(id).as_deref(), now)?;
            let n = tx.prepare_cached(&format!("UPDATE logged_exercise SET skipped = 1, {} WHERE id = ?1 AND skipped = 0", stamp("?2")))?
                .execute(params![le, now])?;
            if n > 0 { skipped.push(id.clone()); }
        }
        set_draft_list(&tx, s, "fit_skipped", &skipped, now)?;
        tx.prepare_cached("UPDATE workout_draft SET minutes_left = ?1, updated_at = ?2 WHERE session_id = ?3")?.execute(params![minutes, now, s])?;
        tx.commit()?;
        Ok(TimeFit { minutes, skipped })
    }

    /// The fit's Undo: un-skips what the last fit skipped (only those still skipped, so a later hand
    /// toggle stands) and forgets the fit.
    pub fn undo_time_fit(&mut self, s: SessionId, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        open_session(&tx, s)?;
        let previous = draft_list(&tx, s, "fit_skipped")?;
        unskip(&tx, s, &previous, now)?;
        set_draft_list(&tx, s, "fit_skipped", &[], now)?;
        tx.prepare_cached("UPDATE workout_draft SET minutes_left = NULL, updated_at = ?1 WHERE session_id = ?2")?.execute(params![now, s])?;
        tx.commit()?;
        Ok(())
    }
}

fn unskip(tx: &rusqlite::Connection, s: SessionId, ids: &[String], now: i64) -> Result<()> {
    for id in ids {
        tx.prepare_cached(&format!("UPDATE logged_exercise SET skipped = 0, {} WHERE session_id = ?1 AND exercise_id = ?2 AND deleted = 0 AND skipped = 1", stamp("?3")))?
            .execute(params![s, id, now])?;
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::avex::workout::tests::{set, with_program, DB, FLY, RAISE, STACK};
    use crate::avex::write::Load;

    fn temp_dir() -> std::path::PathBuf {
        let dir = std::env::temp_dir().join(format!("relay-gym-avex-{}", super::super::new_uid()));
        std::fs::create_dir_all(&dir).unwrap();
        dir
    }

    #[test]
    fn the_rest_timer_survives_closing_and_reopening_the_store() {
        let dir = temp_dir();
        let path = dir.join("avex.db");
        let timer = RestTimer::start(10_000, 120).pause(40_000);
        let s = {
            let mut a = Avex::open(&path).unwrap();
            let s = a.start_workout("push", 1_000).unwrap();
            a.set_rest_timer(s, Some(&RestTimer::start(5_000, 90)), 5_000).unwrap();
            a.set_rest_timer(s, Some(&timer), 40_000).unwrap();
            s
        };
        let mut a = Avex::open(&path).unwrap();
        assert_eq!(a.rest_timer(s).unwrap(), Some(timer));
        assert_eq!(a.active_workout().unwrap().unwrap().draft.unwrap().rest_timer(), Some(timer));
        assert_eq!(timer.remaining_seconds(999_999), 90, "paused, it waits");
        a.set_rest_timer(s, None, 50_000).unwrap();
        assert_eq!(a.rest_timer(s).unwrap(), None);
        a.finish_workout(s, 60_000).unwrap();
        assert_eq!(a.rest_timer(s).unwrap(), None, "the draft goes at finish");
        assert!(matches!(a.set_rest_timer(s, Some(&timer), 70_000), Err(AvexError::Invalid(_))));
        drop(a);
        std::fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn a_rest_is_logged_with_how_it_ended_and_bends_the_next_prescription() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let s = a.start_workout("push", 1_000).unwrap();
        let plain = a.rest_for_next_set(s, DB).unwrap();
        assert_eq!(plain.seconds, 120, "a compound with no history");
        for i in 0..8 {
            a.log_rest(&NewRest {
                session: s, exercise_id: DB.into(), set_index: i, planned_seconds: 120, realized_seconds: 90,
                ended_by: if i == 0 { RestEnd::Skipped } else { RestEnd::NextSet }, seconds_added: 0, logged_at: 2_000 + i,
            }).unwrap();
        }
        let ended: Vec<String> = a.conn.prepare("SELECT ended_by FROM rest_event ORDER BY id").unwrap()
            .query_map([], |r| r.get(0)).unwrap().map(|r| r.unwrap()).collect();
        assert_eq!((ended[0].as_str(), ended[1].as_str()), ("skipped", "next_set"));
        let bent = a.rest_for_next_set(s, DB).unwrap();
        assert_eq!(bent.seconds, 90, "eight rests at 3/4 of the base: {}", bent.reason);
        // A hard last set adds 15 s; a saved rest wins outright.
        a.log_set(&crate::avex::write::LogSet { rpe: Some(9.0), ..set(s, DB, Load::Lb(20.0), 10, 3_000) }).unwrap();
        assert_eq!(a.rest_for_next_set(s, DB).unwrap().seconds, 105);
        a.set_rest(DB, Some(200), 3_100).unwrap();
        assert_eq!(a.rest_for_next_set(s, DB).unwrap(), RestPrescription { seconds: 200, reason: "your custom rest for this exercise".into(), light: false });
        // A set at 10 after 20s today is a light set: capped at a minute.
        a.set_rest(DB, None, 3_200).unwrap();
        a.log_set(&set(s, DB, Load::Lb(10.0), 10, 3_300)).unwrap();
        let light = a.rest_for_next_set(s, DB).unwrap();
        assert!(light.light && light.seconds == 60, "{light:?}");
        a.set_setting("rest_isolation_seconds", "75", 3_400).unwrap();
        assert_eq!(a.rest_for_next_set(s, RAISE).unwrap().seconds, 75);
        assert!(matches!(a.log_rest(&NewRest { session: s, exercise_id: DB.into(), set_index: 0, planned_seconds: 60, realized_seconds: 0,
            ended_by: RestEnd::Expired, seconds_added: 0, logged_at: 4_000 }), Err(AvexError::Invalid(_))));
    }

    #[test]
    fn warm_up_ticks_and_not_today_or_this_week() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        a.conn.execute("INSERT INTO warmup_item (uid, day_key, label, position, updated_at) VALUES ('w1', 'push', 'Arm circles', 0, 1), ('w2', 'push', 'Band pulls', 1, 1)", []).unwrap();
        let s = a.start_workout("push", 1_000).unwrap();
        a.tick_warmup(s, "w2", true, 2_000).unwrap();
        a.tick_warmup(s, "w1", true, 2_001).unwrap();
        a.tick_warmup(s, "w2", false, 2_002).unwrap();
        let day = a.day_with_targets("push").unwrap().unwrap();
        assert_eq!(day.warmup.iter().map(|w| w.label.as_str()).collect::<Vec<_>>(), ["Arm circles", "Band pulls"]);
        assert_eq!(day.warmup_done, ["w1"]);
        let tz = jiff::tz::TimeZone::fixed(jiff::tz::offset(-5));
        // 2026-12-02 is a Wednesday; 15:00 at -05:00.
        let wed = jiff::civil::date(2026, 12, 2).at(15, 0, 0, 0).to_zoned(tz.clone()).unwrap().timestamp().as_millisecond();
        let at = |y, m, d| jiff::civil::date(y, m, d).to_zoned(tz.clone()).unwrap().timestamp().as_millisecond();
        assert_eq!(warmup_off_until(wed, &tz, WarmupOff::Today), at(2026, 12, 3));
        assert_eq!(warmup_off_until(wed, &tz, WarmupOff::ThisWeek), at(2026, 12, 7));
        let mon = at(2026, 12, 7) + 1;
        assert_eq!(warmup_off_until(mon, &tz, WarmupOff::ThisWeek), at(2026, 12, 14), "a Monday goes to the next one");
        assert!(!a.warmup_off(wed).unwrap());
        a.disable_warmup(warmup_off_until(wed, &tz, WarmupOff::Today), 3_000).unwrap();
        assert!(a.warmup_off(wed).unwrap() && !a.warmup_off(at(2026, 12, 3)).unwrap());
    }

    #[test]
    fn the_time_fit_skips_accessories_first_and_undo_puts_them_back() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let s = a.start_workout("push", 1_000).unwrap();
        a.log_set(&set(s, RAISE, Load::Lb(10.0), 12, 1_500)).unwrap();
        // Bench 3 sets (≈7 min), stack bench 2 (≈4 min), fly 3 (≈4.5 min), raise started (2 left).
        let fit = a.fit_workout_to_time(s, 15, 2_000).unwrap();
        assert_eq!(fit, TimeFit { minutes: 15, skipped: vec![FLY.into()] }, "the started raise and both compounds stay");
        let day = a.day_with_targets("push").unwrap().unwrap();
        assert_eq!(day.fit_minutes, Some(15));
        assert!(day.slots[2].skipped && day.slots[2].fit_skipped && !day.slots[1].skipped);
        // A second fit starts from the whole day again.
        let wide = a.fit_workout_to_time(s, 60, 2_100).unwrap();
        assert!(wide.skipped.is_empty());
        assert!(!a.day_with_targets("push").unwrap().unwrap().slots[2].skipped);
        let tight = a.fit_workout_to_time(s, 5, 2_200).unwrap();
        assert_eq!(tight.skipped, [STACK.to_string(), FLY.to_string()], "two kept at least: the started one and the first compound");
        // A hand toggle after the fit stands through its Undo.
        a.skip_exercise(s, STACK, None, false, 2_300).unwrap();
        a.skip_exercise(s, DB, None, true, 2_301).unwrap();
        a.undo_time_fit(s, 2_400).unwrap();
        let day = a.day_with_targets("push").unwrap().unwrap();
        assert_eq!(day.slots.iter().map(|c| c.skipped).collect::<Vec<_>>(), [true, false, false, false]);
        assert_eq!(day.fit_minutes, None);
        assert!(day.slots.iter().all(|c| !c.fit_skipped));
        // The pure rule: nothing fits in zero minutes but two are always kept.
        let t = |id: &str, compound, started| TimedExercise { id: id.into(), remaining_sets: 3, rest_seconds: 90, compound, started };
        assert_eq!(fit_to_time(&[t("a", false, false), t("b", true, false), t("c", false, false), t("d", true, false)], 0), ["a", "c"]);
        assert!(fit_to_time(&[t("a", false, false)], 0).is_empty());
    }
}

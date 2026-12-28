//! What the app does by itself, so the owner only trains (new, 2026-12-28; his words: "whataver
//! should be done or changed after a session needs to be done").
//!
//! - [`Avex::after_workout`], at Finish: settles the coach's earlier changes, makes at most one
//!   more on a lift trained today, and works out the same day's targets for next time.
//! - [`Avex::keep_order`]: the plan's days come in their order on the weekdays he trains. A missed
//!   day is the next one done, not lost; a workout cut under half comes again.
//! - [`Avex::replace_lift`]: a lift that hurts or that he dislikes leaves the plan, and the app
//!   picks what takes its place.
//! - [`Avex::adopt_written_plan`]: a store with a drawn plan moves once to the written one
//!   ([`crate::plans`]), and can go back.

use super::coach::{setting_in, CoachChange, SLOT_KINDS};
use super::read::Program;
use super::{invalid, Avex, AvexError, DayView, Liking, Result, SessionId, SwapScope};
use crate::coach::GearThresholds;
use crate::generator::{difficulty_rank, rank_swap_candidates};
use crate::library::{self, ExerciseDef};
use crate::program::goal_profiles::max_difficulty;
use crate::progression::AdaptThresholds;
use crate::week::planner::{Decision, PassInputs};
use crate::week::{self as wk, gearpass, watch, DAY_MS};
use jiff::tz::TimeZone;
use rusqlite::{params, OptionalExtension};
use serde_json::json;
use std::collections::BTreeSet;

/// What a stalled lift gets right after the workout that shows it. Another set is the weekly pass's
/// to add, one a week: more work on a lift that is still gaining is no hurry.
const FOR_A_STALL: [&str; 5] = ["swap", "rep_shift", "band_up", "harder_variant", "tempo"];

/// Filed under the quads and the glutes by the machine's chart, and no stand-in for a squat.
const NO_STAND_IN: [&str; 2] = ["mwm-inner-thigh", "mwm-outer-leg-kick"];

/// Changes to the plan's lifts in any seven days, the weekly pass's counted. Chosen: two, so what
/// a change did can still be told from the rest.
pub const CHANGES_A_WEEK: usize = 2;

/// Set once [`Avex::adopt_written_plan`] has run, so undoing it holds.
pub const WRITTEN_PLAN_KEY: &str = "written_plan";

/// What Finish did.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct AfterWorkout {
    /// The coach's changes just now, put-backs included.
    pub changes: Vec<CoachChange>,
    /// The day trained, with its targets for next time. `None` when it left the plan.
    pub next: Option<DayView>,
    /// Under half of it was done: the same day comes again.
    pub again: bool,
}

/// Why a lift is replaced.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Why { Hurts, Dislike }

impl Avex {
    /// What the app does each time it comes to the front, before anything is shown: the written plan
    /// taken up, a lighter week or a part left out ended when its time is up, the coach's changes
    /// judged, the week's pass, and the days laid from today on. Doing it again changes nothing.
    pub fn catch_up(&mut self, now: i64, tz: &TimeZone) -> Result<()> {
        self.adopt_written_plan(now, tz)?;
        // The plan first: the coach's changes are to its slots. After the deload the part left out,
        // as a deload may have replaced that week's plan.
        self.restore_deload(now, tz)?;
        self.restore_week_skip(now, tz)?;
        self.watch_outcomes(now, tz)?;
        self.run_weekly_pass(now, tz)?;
        self.keep_order(now, tz)?;
        Ok(())
    }

    /// Runs once a workout is finished: see the module's notes.
    pub fn after_workout(&mut self, s: SessionId, now: i64, tz: &TimeZone) -> Result<AfterWorkout> {
        let (day_key, untracked): (String, bool) = self.conn.prepare_cached("SELECT day_key, is_untracked FROM session WHERE id = ?1 AND finished_at IS NOT NULL")?
            .query_row([s], |r| Ok((r.get(0)?, r.get(1)?))).optional()?.ok_or_else(|| AvexError::NotFound(format!("No finished workout {s}")))?;
        let newest: i64 = self.conn.query_row("SELECT IFNULL(MAX(id), 0) FROM coach_change", [], |r| r.get(0))?;
        if !untracked {
            self.watch_outcomes(now, tz)?;
            self.change_one(s, now, tz)?;
        }
        let again = self.program()?.is_some_and(|p| p.days.iter().any(|d| d.day_key == day_key)) && self.cut_short(s)?;
        self.keep_order(now, tz)?;
        Ok(AfterWorkout {
            changes: self.changes()?.into_iter().filter(|c| c.id > newest && c.status == "applied").collect(),
            next: self.day_with_targets_at(&day_key, None)?,
            again,
        })
    }

    /// The one change this workout calls for, if any: the weekly pass's rules, held to the lifts it
    /// trained that no running change is still being judged on. A lighter week is the weekly
    /// pass's own, as it starts on a Monday.
    fn change_one(&mut self, s: SessionId, now: i64, tz: &TimeZone) -> Result<()> {
        if self.deload_running(now, tz)?.is_some() { return Ok(()); }
        let c = self.coach_read(now, tz)?;
        let Some(p) = &c.program else { return Ok(()) };
        let recent = c.changes.iter().filter(|d| d.status == "applied" && SLOT_KINDS.contains(&d.kind.as_str()) && d.applied_at.is_some_and(|a| a > now - 7 * DAY_MS)).count();
        if recent >= CHANGES_A_WEEK { return Ok(()); }
        let trained: BTreeSet<String> = self.conn.prepare_cached(
            "SELECT DISTINCT le.exercise_id FROM logged_exercise le JOIN logged_set ls ON ls.logged_exercise_id = le.id
             WHERE le.session_id = ?1 AND le.deleted = 0 AND ls.deleted = 0 AND IFNULL(ls.set_type, '') <> 'warmup'",
        )?.query_map([s], |r| r.get(0))?.collect::<rusqlite::Result<_>>()?;
        let pending: Vec<watch::Change> = c.changes.iter().filter(|d| d.status == "applied" && d.outcome == watch::PENDING && d.kind != "gear_advice").map(CoachChange::watch).collect();
        let watched: BTreeSet<&str> = pending.iter().flat_map(|d| [Some(d.target_key.as_str()), d.payload.as_deref()]).flatten().collect();
        let slots = || p.days.iter().flat_map(|d| &d.slots);
        let all: Vec<watch::Change> = c.changes.iter().map(CoachChange::watch).collect();
        let inputs = PassInputs {
            experience: p.params.experience.clone(),
            sessions_target: p.params.days_per_week.max(0) as usize,
            locked_exercise_ids: slots().filter(|x| x.locked || !trained.contains(&x.exercise_id) || watched.contains(x.exercise_id.as_str())).map(|x| x.exercise_id.clone()).collect(),
            volume_locked_muscles: watch::volume_locked(&pending, &[], &|id| library::by_id(id).map(|d| d.muscle)),
            volume_net_by_muscle: watch::volume_bias(&all),
            revert_proposals: Vec::new(),
            declined_structural: watch::declined(&all),
            block_phase: self.day_phase(now, tz)?,
            peak_keeps_sets: true,
        };
        let r = gearpass::run(&c.snap, &inputs, &AdaptThresholds::default(), &c.gear, &GearThresholds::default(), &c.extras);
        let Some(d) = r.decisions.iter().find(|d| FOR_A_STALL.contains(&d.kind.as_str())) else { return Ok(()) };
        let tx = self.conn.unchecked_transaction()?;
        self.apply_decision(&tx, &wk::week_id_at(now, tz), d, &c, None, now, tz)?;
        tx.commit()?;
        Ok(())
    }

    /// Whether a finished workout logged under half the sets its day plans.
    fn cut_short(&self, s: SessionId) -> Result<bool> {
        Ok(self.conn.prepare_cached(
            "SELECT s.set_count * 2 < (SELECT IFNULL(SUM(ps.sets), 0) FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id
                 WHERE pd.day_key = s.day_key AND ps.deleted = 0 AND pd.deleted = 0
                   AND pd.program_id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1))
             FROM session s WHERE s.id = ?1")?.query_row([s], |r| r.get(0))?)
    }

    /// The place in the program of the day to train next: the one after the day last trained, that
    /// day again when it was cut short, the first when none of its days was trained.
    pub(super) fn next_in_order(&self, p: &Program) -> Result<usize> {
        let done: Vec<(SessionId, String)> = self.conn.prepare_cached(
            "SELECT id, day_key FROM session WHERE deleted = 0 AND finished_at IS NOT NULL AND is_untracked = 0 ORDER BY started_at DESC, id DESC LIMIT 30")?
            .query_map([], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
        for (id, key) in done {
            let Some(i) = p.days.iter().position(|d| d.day_key == key) else { continue };
            return Ok(if self.cut_short(id)? { i } else { (i + 1) % p.days.len() });
        }
        Ok(0)
    }

    /// Lays the program's days over the weekdays he trains in their order, from the next training
    /// day on ([`Self::next_in_order`]), and writes the schedule when that moved something. The
    /// weekdays stay. Not under an open workout. Returns whether it moved anything.
    pub fn keep_order(&mut self, now: i64, tz: &TimeZone) -> Result<bool> {
        let (Some(p), Some(week)) = (self.program()?, self.schedule()?) else { return Ok(false) };
        let on: Vec<usize> = (0..7).filter(|i| !week[*i].is_empty()).collect();
        if on.is_empty() || p.days.is_empty() || self.active_workout()?.is_some() { return Ok(false); }
        let date = wk::date_of(now, tz);
        let today = date.weekday().to_monday_zero_offset() as usize;
        let trained: bool = self.conn.prepare_cached("SELECT EXISTS (SELECT 1 FROM session WHERE deleted = 0 AND finished_at IS NOT NULL AND is_untracked = 0 AND started_at >= ?1)")?
            .query_row([wk::start_of_day_ms(date, tz)], |r| r.get(0))?;
        let first = on.iter().position(|d| *d > today || (*d == today && !trained)).unwrap_or(0);
        let next = self.next_in_order(&p)?;
        let mut laid = week.clone();
        for k in 0..on.len() { laid[on[(first + k) % on.len()]] = p.days[(next + k) % p.days.len()].day_key.clone(); }
        if laid == week { return Ok(false); }
        let tx = self.conn.transaction()?;
        Avex::put_schedule_in(&tx, &laid, now, true)?;
        tx.commit()?;
        Ok(true)
    }

    /// Takes the lift on `slot_key` out of the plan, on every day that holds it, and puts the best
    /// other lift for the muscle in its place: for one that hurts, one that loads none of the same
    /// joints. The lift is hidden from the coach's picks until the owner shows it again. Sets he
    /// already logged of it today stay. Returns what took its place; `None` when nothing fits, and
    /// then the day goes on without it (the day page puts it back).
    pub fn replace_lift(&mut self, s: Option<SessionId>, slot_key: &str, why: Why, now: i64) -> Result<Option<String>> {
        let p = self.program()?.ok_or_else(|| AvexError::NotFound("There is no program".into()))?;
        let slot = p.days.iter().flat_map(|d| &d.slots).find(|x| x.slot_key == slot_key).ok_or_else(|| AvexError::NotFound(format!("No slot {slot_key}")))?.clone();
        let today = match s { Some(s) => super::workout::draft_swaps(&self.conn, s)?.get(slot_key).cloned(), None => None };
        let id = today.unwrap_or(slot.exercise_id.clone());
        let Some(def) = library::by_id(&id) else { return invalid("That lift is not in the library") };
        let hardest = difficulty_rank(max_difficulty(&p.params.experience));
        let pick = |a: &Avex, slot: &str| -> Result<Option<&'static ExerciseDef>> {
            let fits: Vec<&'static ExerciseDef> = a.swap_options(s, slot)?.into_iter().filter(|d| d.id != id && !NO_STAND_IN.contains(&d.id) && difficulty_rank(d.difficulty) <= hardest)
                .filter(|d| why == Why::Dislike || !d.contraindications().iter().any(|x| def.contraindications().contains(x))).collect();
            let mut ranked = rank_swap_candidates(def, &fits, &BTreeSet::new());
            // For one that hurt: what is easy on the joints first, then another movement than it.
            if why == Why::Hurts { ranked.sort_by_key(|d| (d.contraindications().len(), d.pattern() == def.pattern())); }
            Ok(ranked.into_iter().next())
        };
        let logged: bool = match s {
            Some(s) => self.conn.prepare_cached("SELECT EXISTS (SELECT 1 FROM logged_exercise le JOIN logged_set ls ON ls.logged_exercise_id = le.id
                WHERE le.session_id = ?1 AND le.exercise_id = ?2 AND le.deleted = 0 AND ls.deleted = 0)")?.query_row(params![s, id], |r| r.get(0))?,
            None => false,
        };
        let first = pick(self, slot_key)?;
        let mut moved = vec![(slot_key.to_string(), first)];
        for x in p.days.iter().flat_map(|d| &d.slots).filter(|x| x.slot_key != slot_key && x.exercise_id == id) {
            moved.push((x.slot_key.clone(), pick(self, &x.slot_key)?));
        }
        for (key, to) in &moved {
            let Some(d) = to else {
                let alone = p.days.iter().any(|d| d.slots.len() < 2 && d.slots.iter().any(|x| x.slot_key == *key));
                if !alone {
                    self.conn.prepare_cached(&format!("UPDATE program_slot SET deleted = 1, {} WHERE slot_key = ?2 AND deleted = 0
                        AND day_id IN (SELECT id FROM program_day WHERE program_id = ?3)", super::records::stamp("?1")))?.execute(params![now, key, p.id])?;
                }
                continue;
            };
            self.swap(s.filter(|_| key == slot_key && !logged), key, d.id, SwapScope::EveryWeek, now)?;
            // The app's pick, so the coach may still work on it.
            self.conn.prepare_cached(&format!("UPDATE program_slot SET source = 'coach', locked = 0, {} WHERE slot_key = ?2 AND deleted = 0
                AND day_id IN (SELECT id FROM program_day WHERE program_id = ?3)", super::records::stamp("?1")))?.execute(params![now, key, p.id])?;
        }
        self.set_liking(&id, Some(Liking::Disliked), now)?;
        Ok(first.map(|d| d.name.to_string()))
    }

    /// Moves a store whose plan was drawn by the old generator to the written week for as many days
    /// as it trains, on the same weekdays, once. The lifts he hid and the parts he left out stay
    /// out; the history and the old plan stay, and the change can be undone like any other. Waits
    /// while a workout, a lighter week or a part left out for some days runs. Returns whether it did.
    pub fn adopt_written_plan(&mut self, now: i64, tz: &TimeZone) -> Result<bool> {
        if self.setting(WRITTEN_PLAN_KEY)?.is_some() { return Ok(false); }
        let Some(old) = self.program()? else { return Ok(false) };
        if old.params.premade {
            self.set_setting(WRITTEN_PLAN_KEY, "1", now)?;
            return Ok(false);
        }
        if self.active_workout()?.is_some() || self.deload_running(now, tz)?.is_some() || setting_in(&self.conn, super::SKIP_FROM_PROGRAM)?.is_some() { return Ok(false); }
        let week = self.schedule()?;
        let mut on: [bool; 7] = week.as_ref().map(|w| std::array::from_fn(|i| !w[i].is_empty())).unwrap_or_default();
        if !on.contains(&true) { on = crate::plans::weekdays(old.days.len()); }
        let mut params = old.params.clone();
        params.premade = true;
        params.days_per_week = on.iter().filter(|x| **x).count() as i32;
        let mut prefs = old.prefs.clone();
        prefs.disliked.extend(self.hidden_lifts()?);
        let made = crate::plans::week(&params, &prefs);
        self.save_program(&params, &prefs, old.seed, &made, now)?;
        let mut laid: [String; 7] = Default::default();
        for (i, d) in (0..7).filter(|i| on[*i]).zip(&made) { laid[i] = d.key.clone(); }
        let tx = self.conn.unchecked_transaction()?;
        Avex::put_schedule_in(&tx, &laid, now, true)?;
        super::coach::set_in(&tx, WRITTEN_PLAN_KEY, "1", now)?;
        let d = Decision {
            kind: "plan".into(), target_key: "plan".into(), target_name: "Your plan".into(), summary: format!("A new {}-day plan", made.len()),
            reason: "The old plan was drawn at random and could leave a week without rowing. This one trains every big muscle twice a week, with as much pulling as pushing.".into(),
            day_key: String::new(), payload: None,
        };
        let undo = json!({"program_uid": old.uid, "schedule": week.map(|w| super::encode_schedule(&w))}).to_string();
        self.insert_change(&tx, &wk::week_id_at(now, tz), &d, &json!({"kind": "plan", "reason": d.reason}), "applied", Some(&undo), now)?;
        tx.commit()?;
        Ok(true)
    }
}

#[cfg(test)]
mod tests;

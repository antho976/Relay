//! A body part left out of the plan: "no legs for five days", "no arms this week", "no core, ever".
//!
//! Two lengths, and they do different things on purpose:
//!
//! - **For some days** ([`SkipFor::Week`]: a week was the only length until 2026-12-05, and the
//!   names kept it): the workouts lose the part's lifts and nothing else moves (no other lift,
//!   set count or load changes; a day left with fewer than two lifts rests). It is a variant of
//!   the plan: the program it replaced is kept untouched with its schedule and comes back when
//!   the days are over ([`Avex::restore_week_skip`]), the way a deload week's does (`coach.rs`).
//!   [`Avex::set_skip_for`] takes the number of days, [`Avex::set_skip`] means "until Monday".
//!   The parts out for some days share one end: the one set last.
//! - **For good**: the plan itself changes. The generator already knows how
//!   (`GenerationParams::skip_muscles`, Kotlin's body-part levels: with the legs out the week
//!   becomes push, pull and upper days, `splits::for_days`), so the weekdays keep training.

use super::plan::{encode_schedule, parse_schedule};
use super::read::params_json;
use super::records::stamp;
use super::{invalid, new_uid, Avex, AvexError, Program, ProgramDay, ProgramSlot, Result, DELOAD_FROM_PROGRAM};
use crate::generator::{self, GenerationParams, Preferences};
use crate::library::{self, MuscleGroup};
use crate::program::GeneratedDay;
use crate::splits::LEGS;
use crate::week as wk;
use jiff::tz::TimeZone;
use rusqlite::{params, Connection};

/// The parts left out for this week only, as codes ("legs,core"); empty when none.
pub const SKIP_WEEK_PARTS: &str = "skip_week_parts";
/// When the variant ends (ms): the first moment of the day the parts are back.
pub const SKIP_WEEK_UNTIL: &str = "skip_week_until";
/// The program this week's variant replaced (its uid); empty when none runs.
pub const SKIP_FROM_PROGRAM: &str = "skip_from_program";
/// That program's schedule, which comes back with it.
pub const SKIP_FROM_SCHEDULE: &str = "skip_from_schedule";

/// A part of the body the owner can leave out.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SkipPart { Legs, Arms, Core }

impl SkipPart {
    pub const ALL: [SkipPart; 3] = [SkipPart::Legs, SkipPart::Arms, SkipPart::Core];
    pub fn code(self) -> &'static str {
        match self { Self::Legs => "legs", Self::Arms => "arms", Self::Core => "core" }
    }
    pub fn name(self) -> &'static str {
        match self { Self::Legs => "Legs", Self::Arms => "Arms", Self::Core => "Core" }
    }
    /// The lifts that go are those whose own muscle is one of these: with the arms out the curls
    /// and the triceps work go, and a press or a row, which is a chest or back lift, stays.
    pub fn muscles(self) -> &'static [MuscleGroup] {
        match self {
            Self::Legs => &LEGS,
            Self::Arms => &[MuscleGroup::Biceps, MuscleGroup::Triceps],
            Self::Core => &[MuscleGroup::Core],
        }
    }
}

/// The most days a part is left out for; longer than that is "for good".
pub const SKIP_DAYS_MAX: u32 = 28;

/// How long a part is left out.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum SkipFor {
    /// In the plan.
    #[default]
    No,
    /// Out for some days (a week, when it was named), then back by itself.
    Week,
    /// Out until the owner puts it back.
    Always,
}

/// What is left out now.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Skips {
    pub legs: SkipFor,
    pub arms: SkipFor,
    pub core: SkipFor,
    /// When the parts out for some days are back (ms), while any is.
    pub week_until: Option<i64>,
}

impl Skips {
    pub fn of(&self, p: SkipPart) -> SkipFor {
        match p { SkipPart::Legs => self.legs, SkipPart::Arms => self.arms, SkipPart::Core => self.core }
    }
    fn set(&mut self, p: SkipPart, f: SkipFor) {
        match p { SkipPart::Legs => self.legs = f, SkipPart::Arms => self.arms = f, SkipPart::Core => self.core = f }
    }
    /// The parts out for some days only.
    pub fn week_parts(&self) -> Vec<SkipPart> {
        SkipPart::ALL.into_iter().filter(|p| self.of(*p) == SkipFor::Week).collect()
    }
}

fn codes(parts: &[SkipPart]) -> String {
    parts.iter().map(|p| p.code()).collect::<Vec<_>>().join(",")
}

/// What a plan becomes when a part goes out for good or comes back ([`Avex::plan_with`]).
enum NewPlan {
    /// The same days, edited: every slot that stays is the one the plan had.
    Edited(Vec<ProgramDay>),
    /// Other days: the generator's week.
    Made(Vec<GeneratedDay>),
}

/// A day left with fewer lifts than this is no session: it rests (`splits.rs` holds the same line).
const MIN_SLOTS: usize = 2;

fn muscle_of(s: &ProgramSlot) -> Option<MuscleGroup> {
    library::by_id(&s.exercise_id).map(|d| d.muscle)
}

/// `days` with every slot of `skip` taken off, each other slot exactly as it was; a day left too
/// thin to be a session is dropped.
fn without(days: &[ProgramDay], skip: &[MuscleGroup]) -> Vec<ProgramDay> {
    days.iter().filter_map(|d| {
        let mut d = d.clone();
        d.slots.retain(|s| muscle_of(s).is_none_or(|m| !skip.contains(&m)));
        (d.slots.len() >= MIN_SLOTS).then_some(d)
    }).collect()
}

/// `week` with the days that are not in `days` any more resting.
fn kept_week(week: &[String; 7], days: &[ProgramDay]) -> [String; 7] {
    std::array::from_fn(|i| if days.iter().any(|d| d.day_key == week[i]) { week[i].clone() } else { String::new() })
}

/// The generated days laid on the weekdays the plan had, in order; a day more than the plan makes
/// (seven weekdays, six upper-body days) rests.
fn on_days(days: [bool; 7], made: &[GeneratedDay]) -> [String; 7] {
    let mut week: [String; 7] = Default::default();
    for (wd, d) in (0..7).filter(|i| days[*i]).zip(made) {
        week[wd] = d.key.clone();
    }
    week
}

impl Avex {
    /// The week's variant, when one runs: the program it replaced and that program's schedule.
    pub(super) fn week_skip_base(&self) -> Result<Option<(Program, [String; 7])>> {
        let Some(uid) = self.setting(SKIP_FROM_PROGRAM)? else { return Ok(None) };
        let Some(p) = self.program_by(Some(&uid))? else { return Ok(None) };
        let week = self.setting(SKIP_FROM_SCHEDULE)?.map(|s| parse_schedule(&s)).unwrap_or_default();
        Ok(Some((p, week)))
    }

    /// What is left out now. A part is out for good when the plan itself (not this week's variant
    /// of it) skips every muscle of it.
    pub fn skips(&self) -> Result<Skips> {
        let base = self.week_skip_base()?;
        let week_codes = if base.is_some() { self.setting(SKIP_WEEK_PARTS)?.unwrap_or_default() } else { String::new() };
        let plan = match &base {
            Some((p, _)) => Some(p.params.skip_muscles.clone()),
            None => self.program()?.map(|p| p.params.skip_muscles),
        };
        let mut out = Skips::default();
        for p in SkipPart::ALL {
            let always = plan.as_ref().is_some_and(|s| p.muscles().iter().all(|m| s.contains(m)));
            let week = week_codes.split(',').any(|c| c == p.code());
            out.set(p, if always { SkipFor::Always } else if week { SkipFor::Week } else { SkipFor::No });
        }
        if !out.week_parts().is_empty() {
            out.week_until = self.setting(SKIP_WEEK_UNTIL)?.and_then(|v| v.parse().ok());
        }
        Ok(out)
    }

    /// Stores `days` (another program's, edited) as a new program and makes it the active one.
    /// Each slot keeps its key, lift, sets, range, cue, swap and lock; positions are counted again.
    fn save_days(&mut self, params: &GenerationParams, prefs: &Preferences, seed: i64, days: &[ProgramDay], now: i64) -> Result<i64> {
        let tx = self.conn.transaction()?;
        tx.prepare_cached(&format!("UPDATE program SET active = 0, {} WHERE active = 1", stamp("?1")))?.execute([now])?;
        tx.prepare_cached(
            "INSERT INTO program (uid, created_at, seed, days_per_week, goal, experience, emphasis, session_minutes, deload, params, active, updated_at)
             VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, 0, ?9, 1, ?2)",
        )?.execute(params![new_uid(), now, seed, params.days_per_week, params.goal, params.experience, params.emphasis, params.session_minutes,
            params_json(params, prefs).to_string()])?;
        let program = tx.last_insert_rowid();
        for (i, d) in days.iter().enumerate() {
            tx.prepare_cached("INSERT INTO program_day (uid, program_id, day_key, position, name, word, accent_hex, archetype, weekday, updated_at)
                               VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)")?
                .execute(params![new_uid(), program, d.day_key, i as i64, d.name, d.word, d.accent_hex, d.archetype, d.weekday, now])?;
            let day = tx.last_insert_rowid();
            for (j, s) in d.slots.iter().enumerate() {
                tx.prepare_cached("INSERT INTO program_slot (uid, day_id, slot_key, position, exercise_id, sets, reps, source, locked, cue, original_exercise_id, updated_at)
                                   VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12)")?
                    .execute(params![new_uid(), day, s.slot_key, j as i64, s.exercise_id, s.sets, s.reps, s.source, s.locked, s.cue, s.original_exercise_id, now])?;
            }
        }
        tx.commit()?;
        Ok(program)
    }

    /// The plan with `part` out for good (`out`) or back in: its new inputs, and its days.
    ///
    /// The generator is asked what the week looks like with the new inputs. When that is the same
    /// days (the core: no day is built around it), the plan is edited instead of made again: the
    /// part's slots come off, or the generator's slots for it go in where it puts them, and every
    /// other lift, set count, cue and swap stays. When the days themselves change (the legs: a
    /// week of push, pull and upper days), the generator's week is the plan, leaning to the lifts
    /// the owner already does.
    fn plan_with(&self, base: &Program, part: SkipPart, out: bool) -> Result<(GenerationParams, NewPlan)> {
        let mut params = base.params.clone();
        for m in part.muscles() {
            if out { params.skip_muscles.insert(*m); } else { params.skip_muscles.remove(m); }
        }
        params.deload = false;
        let mut prefs = base.prefs.clone();
        prefs.liked.extend(base.days.iter().flat_map(|d| d.slots.iter().map(|s| s.exercise_id.clone())));
        prefs.recent.clear();
        let made = generator::generate(&params, &self.gear()?, &prefs, base.seed);
        if made.is_empty() {
            return invalid("Nothing would be left of the plan");
        }
        let same_days = made.len() == base.days.len() && made.iter().zip(&base.days).all(|(g, d)| g.key == d.day_key);
        if !same_days {
            return Ok((params, NewPlan::Made(made)));
        }
        let mut days = if out { without(&base.days, part.muscles()) } else { base.days.clone() };
        if days.len() != base.days.len() {
            return Ok((params, NewPlan::Made(made)));
        }
        if !out {
            for (d, g) in days.iter_mut().zip(&made) {
                for (j, e) in g.exercises.iter().enumerate() {
                    if !library::by_id(&e.lib_id).is_some_and(|def| part.muscles().contains(&def.muscle)) {
                        continue;
                    }
                    // A key no slot of the day holds (a logged exercise names its slot by it).
                    let n = (0..).map(|n| format!("{}-{}", d.day_key, d.slots.len() + n)).find(|k| d.slots.iter().all(|s| &s.slot_key != k)).unwrap_or_default();
                    let at = j.min(d.slots.len());
                    d.slots.insert(at, ProgramSlot {
                        id: 0, slot_key: n, position: at as i64, exercise_id: e.lib_id.clone(), sets: e.sets, reps: e.reps.clone(),
                        source: "coach".into(), locked: false, cue: String::new(), original_exercise_id: None,
                    });
                }
            }
        }
        Ok((params, NewPlan::Edited(days)))
    }

    /// [`Self::set_skip_for`] with `Week` meaning what it says: until Monday.
    pub fn set_skip(&mut self, part: SkipPart, how: SkipFor, now: i64, tz: &TimeZone) -> Result<()> {
        let to_monday = 7 - wk::date_of(now, tz).weekday().to_monday_zero_offset() as u32;
        self.set_skip_for(part, how, to_monday, now, tz)
    }

    /// Leaves `part` out for `how` long, or puts it back (`SkipFor::No`).
    ///
    /// - `Week`: for `days` days, today the first (1 to [`SKIP_DAYS_MAX`]): the workouts lose the
    ///   part's lifts and nothing else changes; a day left with fewer than two lifts rests. The
    ///   plan comes back the day after. Asked again for a part already out, it moves the end.
    ///   Every part out for some days ends then: there is one variant of the plan, with one end.
    /// - `Always`: the plan itself changes ([`Self::plan_with`]), on the weekdays it had.
    ///
    /// Refused during a deload week (that week's plan is the coach's) and while a workout is open.
    pub fn set_skip_for(&mut self, part: SkipPart, how: SkipFor, days: u32, now: i64, tz: &TimeZone) -> Result<()> {
        let back = wk::plus_days(wk::date_of(now, tz), days.clamp(1, SKIP_DAYS_MAX) as i64);
        let until = wk::start_of_day_ms(back, tz);
        if self.deload_running(now, tz)?.is_some() {
            return invalid("A deload week is running. Change this once it is over.");
        }
        if self.active_workout()?.is_some() {
            return invalid("Finish the workout first.");
        }
        let was = self.skips()?;
        if was.of(part) == how {
            if how == SkipFor::Week && was.week_until != Some(until) {
                self.set_setting(SKIP_WEEK_UNTIL, &until.to_string(), now)?;
            }
            return Ok(());
        }
        let variant = self.week_skip_base()?;
        let (mut base, mut base_week) = match variant.clone() {
            Some(b) => b,
            None => {
                let p = self.program()?.ok_or_else(|| AvexError::NotFound("There is no program".into()))?;
                let week = self.schedule()?.unwrap_or_default();
                (p, week)
            }
        };
        let mut now_skips = was;
        now_skips.set(part, how);

        // The plan itself changes when the part goes out for good or comes back from that.
        if (was.of(part) == SkipFor::Always) != (how == SkipFor::Always) {
            let (params, days) = self.plan_with(&base, part, how == SkipFor::Always)?;
            match days {
                NewPlan::Edited(days) => {
                    self.save_days(&params, &base.prefs, base.seed, &days, now)?;
                }
                NewPlan::Made(made) => {
                    self.save_program(&params, &base.prefs, base.seed, &made, now)?;
                    base_week = on_days(std::array::from_fn(|i| !base_week[i].is_empty()), &made);
                }
            }
            Avex::put_schedule_in(&self.conn, &base_week, now, true)?;
            base = self.program()?.ok_or_else(|| AvexError::NotFound("There is no program".into()))?;
        } else if variant.is_some() {
            // Only this week's variant changes: back to the plan first.
            self.reactivate(&self.conn, base.id, now)?;
            Avex::put_schedule_in(&self.conn, &base_week, now, true)?;
        }

        let week_parts = now_skips.week_parts();
        if week_parts.is_empty() {
            for k in [SKIP_FROM_PROGRAM, SKIP_FROM_SCHEDULE, SKIP_WEEK_PARTS, SKIP_WEEK_UNTIL] {
                if self.setting(k)?.is_some() {
                    self.set_setting(k, "", now)?;
                }
            }
            return Ok(());
        }
        let skip: Vec<MuscleGroup> = week_parts.iter().flat_map(|p| p.muscles().iter().copied()).collect();
        let days = without(&base.days, &skip);
        if days.is_empty() {
            // The plan is the active program again (above): no week's variant runs.
            for k in [SKIP_FROM_PROGRAM, SKIP_FROM_SCHEDULE, SKIP_WEEK_PARTS, SKIP_WEEK_UNTIL] {
                if self.setting(k)?.is_some() {
                    self.set_setting(k, "", now)?;
                }
            }
            return invalid("Nothing would be left of this week");
        }
        let mut params = base.params.clone();
        params.skip_muscles.extend(skip.iter().copied());
        self.save_days(&params, &base.prefs, base.seed, &days, now)?;
        Avex::put_schedule_in(&self.conn, &kept_week(&base_week, &days), now, true)?;
        self.set_setting(SKIP_FROM_PROGRAM, &base.uid, now)?;
        self.set_setting(SKIP_FROM_SCHEDULE, &encode_schedule(&base_week), now)?;
        self.set_setting(SKIP_WEEK_PARTS, &codes(&week_parts), now)?;
        self.set_setting(SKIP_WEEK_UNTIL, &until.to_string(), now)?;
        Ok(())
    }

    /// Puts back the plan a week's variant replaced once its week is over. Returns whether it did.
    pub fn restore_week_skip(&mut self, now: i64, tz: &TimeZone) -> Result<bool> {
        let tx = self.conn.unchecked_transaction()?;
        let done = self.restore_week_skip_in(&tx, now, tz)?;
        tx.commit()?;
        Ok(done)
    }

    /// Ends this week's variant now, whatever the day (a rebuild replaces the plan under it).
    pub(super) fn end_week_skip(&mut self, now: i64) -> Result<bool> {
        let tx = self.conn.unchecked_transaction()?;
        let done = self.put_back_week_skip(&tx, now)?;
        tx.commit()?;
        Ok(done)
    }

    pub(super) fn restore_week_skip_in(&self, c: &Connection, now: i64, _tz: &TimeZone) -> Result<bool> {
        if self.setting(SKIP_FROM_PROGRAM)?.is_none() {
            return Ok(false);
        }
        let until: Option<i64> = self.setting(SKIP_WEEK_UNTIL)?.and_then(|v| v.parse().ok());
        if until.is_some_and(|u| now < u) {
            return Ok(false);
        }
        // A deload served over the variant still runs (its days are the variant's), or a workout
        // of the variant is open: the plan comes back once that is over.
        if self.setting(DELOAD_FROM_PROGRAM)?.is_some() || self.active_workout()?.is_some() {
            return Ok(false);
        }
        self.put_back_week_skip(c, now)
    }

    fn put_back_week_skip(&self, c: &Connection, now: i64) -> Result<bool> {
        let base = self.week_skip_base()?;
        for k in [SKIP_FROM_PROGRAM, SKIP_FROM_SCHEDULE, SKIP_WEEK_PARTS, SKIP_WEEK_UNTIL] {
            if self.setting(k)?.is_some() {
                Avex::set_setting_in(c, k, "", now)?;
            }
        }
        let Some((p, week)) = base else { return Ok(false) };
        self.reactivate(c, p.id, now)?;
        Avex::put_schedule_in(c, &week, now, true)?;
        Ok(true)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::library::by_id;

    const MON: i64 = 1_764_547_200_000; // 2025-12-01T00:00:00Z, a Monday
    const DAY: i64 = 86_400_000;
    const MWF: [bool; 7] = [true, false, true, false, true, false, false];
    const FOUR: [bool; 7] = [true, true, false, true, true, false, false];

    fn store(days: [bool; 7]) -> Avex {
        let mut a = Avex::open_in_memory().unwrap();
        a.rebuild_program(days, "build_muscle", "intermediate", None, 7, MON).unwrap();
        a
    }

    fn muscles(a: &Avex) -> Vec<MuscleGroup> {
        a.program().unwrap().unwrap().days.iter().flat_map(|d| d.slots.iter().map(|s| by_id(&s.exercise_id).unwrap().muscle)).collect()
    }

    /// Every slot that is not of `part`, as (day, key, lift, sets, reps), in order.
    fn others(a: &Avex, part: SkipPart) -> Vec<(String, String, String, u32, String)> {
        a.program().unwrap().unwrap().days.iter().flat_map(|d| d.slots.iter().map(|s| (d.day_key.clone(), s.clone())).collect::<Vec<_>>())
            .filter(|(_, s)| !part.muscles().contains(&by_id(&s.exercise_id).unwrap().muscle))
            .map(|(d, s)| (d, s.slot_key, s.exercise_id, s.sets, s.reps)).collect()
    }

    fn trains(a: &Avex) -> [bool; 7] {
        let week = a.schedule().unwrap().unwrap();
        std::array::from_fn(|i| !week[i].is_empty())
    }

    #[test]
    fn the_arms_go_for_a_number_of_days_and_the_end_can_be_moved() {
        let mut a = store(MWF);
        let tz = TimeZone::UTC;
        let plan = a.program().unwrap().unwrap();
        let arms = [MuscleGroup::Biceps, MuscleGroup::Triceps];
        assert!(muscles(&a).iter().any(|m| arms.contains(m)), "the plan trains the arms");
        let before = others(&a, SkipPart::Arms);
        // Wednesday, for five days: out through Sunday, back on Monday.
        a.set_skip_for(SkipPart::Arms, SkipFor::Week, 5, MON + 2 * DAY, &tz).unwrap();
        assert!(muscles(&a).iter().all(|m| !arms.contains(m)), "no curl, no triceps work");
        assert_eq!(others(&a, SkipPart::Arms), before, "the presses and rows stay as they were");
        let s = a.skips().unwrap();
        assert_eq!((s.arms, s.legs, s.core, s.week_until), (SkipFor::Week, SkipFor::No, SkipFor::No, Some(MON + 7 * DAY)));
        // The same part again with another length only moves the end; the variant is the same.
        let variant = a.program().unwrap().unwrap().id;
        a.set_skip_for(SkipPart::Arms, SkipFor::Week, 12, MON + 2 * DAY, &tz).unwrap();
        assert_eq!(a.program().unwrap().unwrap().id, variant);
        assert_eq!(a.skips().unwrap().week_until, Some(MON + 14 * DAY));
        assert!(!a.restore_week_skip(MON + 7 * DAY, &tz).unwrap(), "past the first end: still out");
        // A second part joins with its own length: the two share the end set last.
        a.set_skip_for(SkipPart::Core, SkipFor::Week, 3, MON + 8 * DAY, &tz).unwrap();
        let s = a.skips().unwrap();
        assert_eq!((s.arms, s.core, s.week_until), (SkipFor::Week, SkipFor::Week, Some(MON + 11 * DAY)));
        assert!(a.restore_week_skip(MON + 11 * DAY, &tz).unwrap());
        assert_eq!(a.program().unwrap().unwrap(), plan, "the plan itself is back, slot for slot");
        // No length is nothing or forever: a day at least, four weeks at most.
        a.set_skip_for(SkipPart::Arms, SkipFor::Week, 0, MON, &tz).unwrap();
        assert_eq!(a.skips().unwrap().week_until, Some(MON + DAY));
        a.set_skip_for(SkipPart::Arms, SkipFor::Week, 400, MON, &tz).unwrap();
        assert_eq!(a.skips().unwrap().week_until, Some(MON + SKIP_DAYS_MAX as i64 * DAY));
        // For good: the plan itself has no arm work, and it comes back when asked.
        a.set_skip(SkipPart::Arms, SkipFor::Always, MON, &tz).unwrap();
        assert_eq!(a.skips().unwrap(), Skips { arms: SkipFor::Always, ..Default::default() });
        assert!(muscles(&a).iter().all(|m| !arms.contains(m)));
        a.set_skip(SkipPart::Arms, SkipFor::No, MON + DAY, &tz).unwrap();
        assert_eq!(a.skips().unwrap(), Skips::default());
        assert!(muscles(&a).iter().any(|m| arms.contains(m)));
    }

    #[test]
    fn this_week_takes_the_parts_lifts_off_and_monday_brings_the_plan_back() {
        let mut a = store(MWF);
        let tz = TimeZone::UTC;
        let plan = a.program().unwrap().unwrap();
        let plan_week = a.schedule().unwrap().unwrap();
        let before = others(&a, SkipPart::Core);
        assert!(muscles(&a).contains(&MuscleGroup::Core));
        a.set_skip(SkipPart::Core, SkipFor::Week, MON + 2 * DAY, &tz).unwrap();
        assert!(muscles(&a).iter().all(|m| *m != MuscleGroup::Core));
        assert_eq!(others(&a, SkipPart::Core), before, "no other lift, set count or range moved");
        assert_eq!(a.schedule().unwrap().unwrap(), plan_week);
        let s = a.skips().unwrap();
        assert_eq!((s.legs, s.core, s.week_until), (SkipFor::No, SkipFor::Week, Some(MON + 7 * DAY)));
        // Sunday night: still out. Monday: the plan itself is back, slot for slot.
        assert!(!a.restore_week_skip(MON + 7 * DAY - 1, &tz).unwrap());
        assert!(a.restore_week_skip(MON + 7 * DAY, &tz).unwrap());
        assert_eq!(a.program().unwrap().unwrap(), plan);
        assert_eq!(a.schedule().unwrap().unwrap(), plan_week);
        assert_eq!(a.skips().unwrap(), Skips::default());
        assert!(!a.restore_week_skip(MON + 8 * DAY, &tz).unwrap(), "once");
    }

    #[test]
    fn a_day_with_nothing_left_this_week_rests_and_trains_again_on_monday() {
        // Four days are upper and lower: with the legs out the two lower days have one lift left.
        let mut a = store(FOUR);
        let tz = TimeZone::UTC;
        let upper = others(&a, SkipPart::Legs).into_iter().filter(|s| s.0.starts_with("upper")).collect::<Vec<_>>();
        a.set_skip(SkipPart::Legs, SkipFor::Week, MON, &tz).unwrap();
        assert_eq!(trains(&a), [true, false, false, true, false, false, false], "the lower days rest");
        assert!(muscles(&a).iter().all(|m| !LEGS.contains(m)));
        assert_eq!(others(&a, SkipPart::Legs), upper, "the upper days are the ones the plan had");
        assert!(a.restore_week_skip(MON + 7 * DAY, &tz).unwrap());
        assert_eq!(trains(&a), FOUR);
        assert!(muscles(&a).iter().any(|m| LEGS.contains(m)));
    }

    #[test]
    fn for_good_without_the_legs_is_a_new_week_on_the_same_weekdays() {
        let mut a = store(FOUR);
        let tz = TimeZone::UTC;
        let before = a.program().unwrap().unwrap();
        a.set_skip(SkipPart::Legs, SkipFor::Always, MON + DAY, &tz).unwrap();
        assert!(muscles(&a).iter().all(|m| !LEGS.contains(m)), "no leg slot is left");
        assert_eq!(trains(&a), FOUR, "the same four weekdays train");
        let after = a.program().unwrap().unwrap();
        let week = a.schedule().unwrap().unwrap();
        assert!(week.iter().filter(|k| !k.is_empty()).all(|k| after.days.iter().any(|d| &d.day_key == k)), "each names a day of the new plan");
        assert_ne!(after.uid, before.uid);
        assert_eq!(after.params.skip_muscles, LEGS.into_iter().collect());
        assert_eq!(a.skips().unwrap(), Skips { legs: SkipFor::Always, ..Default::default() });
        // Monday changes nothing: this is the plan now.
        assert!(!a.restore_week_skip(MON + 8 * DAY, &tz).unwrap());
        assert_eq!(a.program().unwrap().unwrap().uid, after.uid);
        // Putting them back brings leg slots back.
        a.set_skip(SkipPart::Legs, SkipFor::No, MON + 9 * DAY, &tz).unwrap();
        assert!(muscles(&a).iter().any(|m| LEGS.contains(m)));
        assert_eq!(trains(&a), FOUR);
        assert_eq!(a.skips().unwrap(), Skips::default());
    }

    #[test]
    fn for_good_without_the_core_edits_the_plan_and_moves_no_other_lift() {
        let mut a = store(MWF);
        let tz = TimeZone::UTC;
        let before = others(&a, SkipPart::Core);
        let keys: Vec<String> = a.program().unwrap().unwrap().days.iter().map(|d| d.day_key.clone()).collect();
        a.set_skip(SkipPart::Core, SkipFor::Always, MON, &tz).unwrap();
        assert!(muscles(&a).iter().all(|m| *m != MuscleGroup::Core));
        assert_eq!(others(&a, SkipPart::Core), before);
        assert!(a.program().unwrap().unwrap().params.skip_muscles.contains(&MuscleGroup::Core));
        // Back in: core slots again, every other slot still where and what it was.
        a.set_skip(SkipPart::Core, SkipFor::No, MON + DAY, &tz).unwrap();
        let p = a.program().unwrap().unwrap();
        assert!(muscles(&a).contains(&MuscleGroup::Core));
        assert_eq!(others(&a, SkipPart::Core), before);
        assert_eq!(p.days.iter().map(|d| d.day_key.clone()).collect::<Vec<_>>(), keys);
        for d in &p.days {
            let mut seen = std::collections::BTreeSet::new();
            assert!(d.slots.iter().all(|s| seen.insert(s.slot_key.clone())), "no two slots of {} share a key", d.day_key);
        }
        assert!(p.params.skip_muscles.is_empty());
    }

    #[test]
    fn this_week_and_for_good_combine_and_each_ends_on_its_own() {
        let mut a = store(FOUR);
        let tz = TimeZone::UTC;
        a.set_skip(SkipPart::Core, SkipFor::Always, MON, &tz).unwrap();
        a.set_skip(SkipPart::Legs, SkipFor::Week, MON + DAY, &tz).unwrap();
        assert!(muscles(&a).iter().all(|m| !LEGS.contains(m) && *m != MuscleGroup::Core));
        let s = a.skips().unwrap();
        assert_eq!((s.legs, s.core), (SkipFor::Week, SkipFor::Always));
        // The week's part taken back by hand: the plan under it (no core) is back at once.
        a.set_skip(SkipPart::Legs, SkipFor::No, MON + 2 * DAY, &tz).unwrap();
        assert!(muscles(&a).iter().any(|m| LEGS.contains(m)));
        assert!(muscles(&a).iter().all(|m| *m != MuscleGroup::Core));
        assert_eq!(a.skips().unwrap(), Skips { core: SkipFor::Always, ..Default::default() });
        assert_eq!(trains(&a), FOUR);
        // Out again for the week, then for good while the week's variant runs: the variant ends.
        a.set_skip(SkipPart::Legs, SkipFor::Week, MON + 2 * DAY, &tz).unwrap();
        a.set_skip(SkipPart::Legs, SkipFor::Always, MON + 3 * DAY, &tz).unwrap();
        assert_eq!(a.skips().unwrap(), Skips { legs: SkipFor::Always, core: SkipFor::Always, ..Default::default() });
        assert!(!a.restore_week_skip(MON + 7 * DAY, &tz).unwrap());
        assert!(muscles(&a).iter().all(|m| !LEGS.contains(m) && *m != MuscleGroup::Core));
        assert_eq!(trains(&a), FOUR);
    }

    #[test]
    fn a_rebuild_ends_the_weeks_variant_and_keeps_what_is_out_for_good() {
        let mut a = store(MWF);
        let tz = TimeZone::UTC;
        a.set_skip(SkipPart::Core, SkipFor::Always, MON, &tz).unwrap();
        a.set_skip(SkipPart::Legs, SkipFor::Week, MON, &tz).unwrap();
        assert!(a.move_days([false, true, false, true, false, true, false], MON).is_err(), "the days do not move under a week's variant");
        a.rebuild_program(FOUR, "build_muscle", "intermediate", None, 9, MON + DAY).unwrap();
        assert_eq!(a.skips().unwrap(), Skips { core: SkipFor::Always, ..Default::default() });
        assert!(muscles(&a).iter().any(|m| LEGS.contains(m)), "the legs were out for the week only");
        assert!(muscles(&a).iter().all(|m| *m != MuscleGroup::Core));
        let rebuilt = a.program().unwrap().unwrap().uid;
        assert!(!a.restore_week_skip(MON + 7 * DAY, &tz).unwrap(), "nothing is put back over the rebuild");
        assert_eq!(a.program().unwrap().unwrap().uid, rebuilt);
    }

    #[test]
    fn it_is_refused_while_a_workout_is_open_and_with_no_program() {
        let tz = TimeZone::UTC;
        let mut none = Avex::open_in_memory().unwrap();
        assert!(none.set_skip(SkipPart::Legs, SkipFor::Week, MON, &tz).is_err());
        assert_eq!(none.skips().unwrap(), Skips::default());
        let mut a = store(MWF);
        let key = a.program().unwrap().unwrap().days[0].day_key.clone();
        a.start_workout(&key, MON).unwrap();
        let e = a.set_skip(SkipPart::Legs, SkipFor::Week, MON, &tz).unwrap_err();
        assert!(e.to_string().contains("Finish the workout"), "{e}");
    }
}

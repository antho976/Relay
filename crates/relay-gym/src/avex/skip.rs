//! A body part left out of the plan: "no legs for five days", "no arms this week", "no core, ever".
//!
//! Two lengths, and since 2026-12-06 one rule for what the plan becomes ([`Avex::plan_with`]):
//! the generator is asked for the week without the part (`GenerationParams::skip_muscles`,
//! Kotlin's body-part levels, made whole by `splits::adapt`), and the training adapts instead of
//! being the old plan with holes in it.
//!
//! - When that week has the same days (the arms, the core), the plan is **edited**: the part's
//!   lifts come off, every lift that stays is the one the plan had, with its sets, range, cue and
//!   swap, and what the generator's week gains (a lift for a day left thin, one the day's cap had
//!   no room for) comes in.
//! - When the days themselves change (the legs: half an upper and lower week would rest), the
//!   generator's week **is** the plan, on the weekdays the plan had: push and pull days with a
//!   lower-back lift on two of them and the core on the others, leaning to the lifts the owner
//!   already does. The hinge is filed under the hamstrings and stays, for the back
//!   (`GenerationParams::leaves_out`).
//!
//! - **For some days** ([`SkipFor::Week`]: a week was the only length until 2026-12-05, and the
//!   names kept it): that plan is a variant. The program it replaced is kept untouched with its
//!   schedule and comes back when the days are over ([`Avex::restore_week_skip`]), the way a
//!   deload week's does (`coach.rs`). [`Avex::set_skip_for`] takes the number of days,
//!   [`Avex::set_skip`] means "until Monday". The parts out for some days share one end: the one
//!   set last.
//! - **For good**: that plan is the plan.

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
use std::collections::BTreeSet;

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

fn muscle_of(s: &ProgramSlot) -> Option<MuscleGroup> {
    library::by_id(&s.exercise_id).map(|d| d.muscle)
}

fn lifts_of(d: &GeneratedDay, m: MuscleGroup) -> usize {
    d.exercises.iter().filter(|e| library::by_id(&e.lib_id).is_some_and(|x| x.muscle == m)).count()
}

/// `day` (a day of the plan) taken from what the generator made of the plan's inputs (`was`) to
/// what it makes of the new ones (`made`, `params`). Nothing the plan holds moves but this:
///
/// - the lifts with no place any more come off;
/// - the lifts of a muscle that came back go in where the generator puts them;
/// - a day now shorter than the generator's takes the generator's lift for a muscle its day
///   gained one of (a day left thin, a lift the day's cap had no room for);
/// - a day now longer than the generator's (a part came back) gives up the lift of a muscle its
///   day lost one of: the last the coach chose, and one the owner swapped in only when there is
///   no other (a locked lift never).
///
/// `whole` (the same parts out, the plan stored before the week was made whole round them): the
/// day follows the generator's lift for lift, a full day too, so a second curl gives its place
/// to the lower back.
///
/// A lift that comes in is the generator's, as every lift of a generated plan (`source` "coach").
fn edited(mut day: ProgramDay, was: Option<&GeneratedDay>, made: &GeneratedDay, params: &GenerationParams, came_back: &BTreeSet<MuscleGroup>, whole: bool) -> ProgramDay {
    day.slots.retain(|s| library::by_id(&s.exercise_id).is_none_or(|d| !params.leaves_out(d)));
    let has = |d: &ProgramDay, m: MuscleGroup| d.slots.iter().filter(|s| muscle_of(s) == Some(m)).count();
    let now = |m: MuscleGroup| lifts_of(made, m);
    // A plan the generator does not know (imported, its days renamed): only the part moves.
    let before = |m: MuscleGroup| match was { Some(w) => lifts_of(w, m), None if came_back.contains(&m) => 0, None => now(m) };
    let give_up = |day: &mut ProgramDay, m: Option<MuscleGroup>| -> bool {
        let spare = |s: &ProgramSlot, coach: bool| !s.locked && (s.source == "coach") == coach
            && muscle_of(s).is_some_and(|x| m.is_none_or(|m| m == x) && before(x) > now(x) && has(day, x) > now(x));
        let at = day.slots.iter().rposition(|s| spare(s, true)).or_else(|| day.slots.iter().rposition(|s| spare(s, false)));
        at.map(|i| day.slots.remove(i)).is_some()
    };
    if whole {
        for m in MuscleGroup::ALL {
            for _ in now(m)..before(m) {
                if !give_up(&mut day, Some(m)) { break; }
            }
        }
    }
    for back in [true, false] {
        for m in MuscleGroup::ALL.into_iter().filter(|m| came_back.contains(m) == back) {
            // The generator's lifts for the muscle this day does not hold yet, its last ones first in.
            let mut new: Vec<(usize, &crate::program::GeneratedExercise)> = made.exercises.iter().enumerate()
                .filter(|(_, e)| library::by_id(&e.lib_id).is_some_and(|x| x.muscle == m) && day.slots.iter().all(|s| s.exercise_id != e.lib_id)).collect();
            let mut room = now(m).saturating_sub(before(m)).min(now(m).saturating_sub(has(&day, m)));
            if !back && !whole { room = room.min(made.exercises.len().saturating_sub(day.slots.len())); }
            new.drain(..new.len().saturating_sub(room));
            for (j, e) in new {
                // A key no slot of the day holds (a logged exercise names its slot by it).
                let n = (0..).map(|n| format!("{}-{}", day.day_key, day.slots.len() + n)).find(|k| day.slots.iter().all(|s| &s.slot_key != k)).unwrap_or_default();
                let at = j.min(day.slots.len());
                day.slots.insert(at, ProgramSlot {
                    id: 0, slot_key: n, position: at as i64, exercise_id: e.lib_id.clone(), sets: e.sets, reps: e.reps.clone(),
                    source: "coach".into(), locked: false, cue: String::new(), original_exercise_id: None,
                });
            }
        }
    }
    while day.slots.len() > made.exercises.len() && give_up(&mut day, None) {}
    day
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

    /// The plan with exactly `skip` left out: its new inputs, and its days.
    ///
    /// The generator is asked what the week looks like with the new inputs, made whole
    /// (`GenerationParams::adapt`). When that is the same days (the arms, the core: no day is
    /// built around them), the plan is edited instead of made again ([`edited`]): every lift that
    /// stays is the one it had. When the days themselves change (the legs: a week of push and
    /// pull days that keeps the lower back and the core), the generator's week is the plan,
    /// leaning to the lifts the owner already does.
    fn plan_with(&self, base: &Program, skip: &BTreeSet<MuscleGroup>) -> Result<(GenerationParams, NewPlan)> {
        let mut params = base.params.clone();
        let came_back: BTreeSet<MuscleGroup> = params.skip_muscles.difference(skip).copied().collect();
        params.skip_muscles = skip.clone();
        params.deload = false;
        params.adapt = true;
        let mut prefs = base.prefs.clone();
        prefs.liked.extend(base.days.iter().flat_map(|d| d.slots.iter().map(|s| s.exercise_id.clone())));
        prefs.recent.clear();
        let gear = self.gear()?;
        let made = generator::generate(&params, &gear, &prefs, base.seed);
        if made.iter().all(|d| d.exercises.is_empty()) {
            return invalid("Nothing would be left of the plan");
        }
        let same = |g: &[GeneratedDay]| g.len() == base.days.len() && g.iter().zip(&base.days).all(|(g, d)| g.key == d.day_key);
        if !same(&made) {
            return Ok((params, NewPlan::Made(made)));
        }
        let was = generator::generate(&GenerationParams { deload: false, ..base.params.clone() }, &gear, &prefs, base.seed);
        let was = same(&was).then_some(was);
        let whole = !base.params.adapt && *skip == base.params.skip_muscles;
        let days = base.days.iter().enumerate()
            .map(|(i, d)| edited(d.clone(), was.as_ref().map(|w| &w[i]), &made[i], &params, &came_back, whole)).collect();
        Ok((params, NewPlan::Edited(days)))
    }

    /// Saves what [`Self::plan_with`] answered as the active program, on the weekdays `week` trains.
    fn save_plan(&mut self, params: &GenerationParams, base: &Program, plan: NewPlan, week: &[String; 7], now: i64) -> Result<[String; 7]> {
        let week = match plan {
            NewPlan::Edited(days) => {
                self.save_days(params, &base.prefs, base.seed, &days, now)?;
                week.clone()
            }
            NewPlan::Made(made) => {
                self.save_program(params, &base.prefs, base.seed, &made, now)?;
                on_days(std::array::from_fn(|i| !week[i].is_empty()), &made)
            }
        };
        Avex::put_schedule_in(&self.conn, &week, now, true)?;
        Ok(week)
    }

    /// [`Self::set_skip_for`] with `Week` meaning what it says: until Monday.
    pub fn set_skip(&mut self, part: SkipPart, how: SkipFor, now: i64, tz: &TimeZone) -> Result<()> {
        let to_monday = 7 - wk::date_of(now, tz).weekday().to_monday_zero_offset() as u32;
        self.set_skip_for(part, how, to_monday, now, tz)
    }

    /// Leaves `part` out for `how` long, or puts it back (`SkipFor::No`).
    ///
    /// - `Week`: for `days` days, today the first (1 to [`SKIP_DAYS_MAX`]): a variant of the plan
    ///   without the part ([`Self::plan_with`]) on the weekdays it had. The plan comes back the day
    ///   after. Asked again for a part already out, it moves the end. Every part out for some
    ///   days ends then: there is one variant of the plan, with one end.
    /// - `Always`: the plan itself changes the same way. Asked again for a part already out of a
    ///   plan stored before the week was made whole round a skip (2026-12-06), it makes it whole.
    ///
    /// Refused during a deload week (that week's plan is the coach's) and while a workout is open,
    /// when there is something to do.
    pub fn set_skip_for(&mut self, part: SkipPart, how: SkipFor, days: u32, now: i64, tz: &TimeZone) -> Result<()> {
        let back = wk::plus_days(wk::date_of(now, tz), days.clamp(1, SKIP_DAYS_MAX) as i64);
        let until = wk::start_of_day_ms(back, tz);
        let was = self.skips()?;
        let variant = self.week_skip_base()?;
        // Asked for what already is: only an end to move or an old plan to make whole is work.
        let same = was.of(part) == how;
        let moves = same && how == SkipFor::Week && was.week_until != Some(until);
        let old = same && how == SkipFor::Always && variant.is_none() && !super::read::active_params(&self.conn)?.adapt;
        if same && !moves && !old {
            return Ok(());
        }
        if self.deload_running(now, tz)?.is_some() {
            return invalid("A deload week is running. Change this once it is over.");
        }
        if self.active_workout()?.is_some() {
            return invalid("Finish the workout first.");
        }
        if moves {
            self.set_setting(SKIP_WEEK_UNTIL, &until.to_string(), now)?;
        }
        if old {
            let p = self.program()?.ok_or_else(|| AvexError::NotFound("There is no program".into()))?;
            let week = self.schedule()?.unwrap_or_default();
            let (params, plan) = self.plan_with(&p, &p.params.skip_muscles)?;
            self.save_plan(&params, &p, plan, &week, now)?;
        }
        if same {
            return Ok(());
        }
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
            let mut skip = base.params.skip_muscles.clone();
            for m in part.muscles() {
                if how == SkipFor::Always { skip.insert(*m); } else { skip.remove(m); }
            }
            let (params, plan) = self.plan_with(&base, &skip)?;
            base_week = self.save_plan(&params, &base, plan, &base_week, now)?;
            base = self.program()?.ok_or_else(|| AvexError::NotFound("There is no program".into()))?;
        } else if variant.is_some() {
            // Only this week's variant changes: back to the plan first.
            self.reactivate(&self.conn, base.id, now)?;
            Avex::put_schedule_in(&self.conn, &base_week, now, true)?;
        }

        let week_parts = now_skips.week_parts();
        let mut skip = base.params.skip_muscles.clone();
        skip.extend(week_parts.iter().flat_map(|p| p.muscles().iter().copied()));
        let planned = if week_parts.is_empty() { None } else { Some(self.plan_with(&base, &skip)) };
        let Some(Ok((params, plan))) = planned else {
            // The plan is the active program again (above): no variant runs.
            for k in [SKIP_FROM_PROGRAM, SKIP_FROM_SCHEDULE, SKIP_WEEK_PARTS, SKIP_WEEK_UNTIL] {
                if self.setting(k)?.is_some() {
                    self.set_setting(k, "", now)?;
                }
            }
            return planned.map_or(Ok(()), |p| p.map(|_| ()));
        };
        self.save_plan(&params, &base, plan, &base_week, now)?;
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
    use crate::splits::FULL_DAY;

    const MON: i64 = 1_764_547_200_000; // 2025-12-01T00:00:00Z, a Monday
    const DAY: i64 = 86_400_000;
    const MWF: [bool; 7] = [true, false, true, false, true, false, false];
    const FOUR: [bool; 7] = [true, true, false, true, true, false, false];

    fn store(days: [bool; 7]) -> Avex { drawn(days, "build_muscle", "intermediate", 7) }

    /// A store on a plan the generator drew, as every store was before the written plans: what
    /// these tests' lifts and counts are. The written plans' own is the last test here.
    fn drawn(days: [bool; 7], goal: &str, experience: &str, seed: i64) -> Avex {
        let mut a = Avex::open_in_memory().unwrap();
        a.rebuild_program(days, goal, experience, None, seed, MON).unwrap();
        let p = a.program().unwrap().unwrap();
        let params = GenerationParams { premade: false, ..p.params };
        let made = crate::generator::generate(&params, &a.gear().unwrap(), &p.prefs, seed);
        a.save_program(&params, &p.prefs, seed, &made, MON).unwrap();
        let mut week: [String; 7] = Default::default();
        for (wd, d) in (0..7).filter(|i| days[*i]).zip(&made) { week[wd] = d.key.clone(); }
        a.set_schedule(&week, MON).unwrap();
        a
    }

    /// The written week with each part left out for some days and for good: four days still, no
    /// lift of the part, none twice in a day, and the plan whole again after.
    #[test]
    fn a_written_plan_takes_a_part_out_and_gives_it_back() {
        let tz = TimeZone::UTC;
        for part in SkipPart::ALL {
            for how in [SkipFor::Week, SkipFor::Always] {
                let mut a = Avex::open_in_memory().unwrap();
                a.rebuild_program(FOUR, "build_muscle", "beginner", None, 7, MON).unwrap();
                let lifts = |a: &Avex| a.program().unwrap().unwrap().days.iter().map(|d| d.slots.iter().map(|s| (s.exercise_id.clone(), s.sets)).collect::<Vec<_>>()).collect::<Vec<_>>();
                let was = lifts(&a);
                a.set_skip(part, how, MON, &tz).unwrap();
                let p = a.program().unwrap().unwrap();
                println!("{part:?} {how:?}: {:?}", lifts(&a));
                assert_eq!(trains(&a), FOUR);
                for d in &p.days {
                    assert!((4..=6).contains(&d.slots.len()), "{part:?} {how:?}: {} holds {}", d.name, d.slots.len());
                    assert_eq!(d.slots.iter().map(|s| &s.exercise_id).collect::<BTreeSet<_>>().len(), d.slots.len(), "{part:?}: a lift twice on {}", d.name);
                    assert!(d.slots.iter().all(|s| !p.params.leaves_out(by_id(&s.exercise_id).unwrap())), "{part:?} is out");
                }
                a.set_skip(part, SkipFor::No, MON + DAY, &tz).unwrap();
                assert_eq!(lifts(&a), was, "{part:?} {how:?}");
            }
        }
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

    /// Whether every slot of `before` is still there, as it was and in the same order.
    fn kept<T: PartialEq>(before: &[T], after: &[T]) -> bool {
        let mut rest = after.iter();
        before.iter().all(|b| rest.any(|a| a == b))
    }

    /// The lifts of the leg muscles, without the ones the plan keeps for the lower back.
    fn leg_lifts(a: &Avex) -> Vec<String> {
        a.program().unwrap().unwrap().days.iter().flat_map(|d| d.slots.iter().map(|s| s.exercise_id.clone()))
            .filter(|id| LEGS.contains(&by_id(id).unwrap().muscle) && !library::trains_lower_back(id)).collect()
    }

    /// The weekdays (Monday 0) a lower-back lift is trained on.
    fn lower_back_days(a: &Avex) -> Vec<usize> {
        let (p, week) = (a.program().unwrap().unwrap(), a.schedule().unwrap().unwrap());
        (0..7).filter(|i| p.days.iter().any(|d| d.day_key == week[*i] && d.slots.iter().any(|s| library::trains_lower_back(&s.exercise_id)))).collect()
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
        // Changed 2026-12-06 (was: equal). Three full-body days hold eight lifts' worth of slots in
        // six: with the arms gone, Monday has room for the two lifts its cap had left out.
        let after = others(&a, SkipPart::Arms);
        assert!(kept(&before, &after), "the presses and rows stay as they were");
        assert_eq!(after.len(), before.len() + 2, "{after:?}");
        assert!(a.program().unwrap().unwrap().days.iter().all(|d| d.slots.len() == 6), "no day is left thin");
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
        // Changed 2026-12-06 (was: equal): the day that held the core's lift has room for the one
        // its cap had left out.
        let after = others(&a, SkipPart::Core);
        assert!(kept(&before, &after), "no other lift, set count or range moved");
        assert_eq!(after.len(), before.len() + 1, "{after:?}");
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

    /// Changed 2026-12-06. This was `a_day_with_nothing_left_this_week_rests_and_trains_again_on_monday`:
    /// on four days the two lower days rested and half the week was gone. Now the days out are
    /// the week "for good" gives, and the plan itself is back after.
    #[test]
    fn the_legs_out_for_some_days_keep_every_weekday_training_and_the_plan_comes_back() {
        // Four days are upper and lower: with the legs out the two lower days have one lift left.
        let mut a = store(FOUR);
        let tz = TimeZone::UTC;
        let (plan, plan_week) = (a.program().unwrap().unwrap(), a.schedule().unwrap().unwrap());
        a.set_skip_for(SkipPart::Legs, SkipFor::Week, 7, MON, &tz).unwrap();
        assert_eq!(trains(&a), FOUR, "no weekday rests");
        let p = a.program().unwrap().unwrap();
        assert_eq!(p.days.iter().map(|d| d.day_key.as_str()).collect::<Vec<_>>(), ["push-a", "pull-a", "push-b", "pull-b"]);
        assert!(p.days.iter().all(|d| (FULL_DAY..=6).contains(&d.slots.len())), "no thin day");
        assert_eq!(leg_lifts(&a), Vec::<String>::new());
        assert_eq!(lower_back_days(&a), [1, 4], "the lower back on the two pull days");
        assert!(muscles(&a).contains(&MuscleGroup::Core), "the core kept its place");
        assert_eq!(a.skips().unwrap(), Skips { legs: SkipFor::Week, week_until: Some(MON + 7 * DAY), ..Default::default() });
        assert!(a.move_days([false, true, true, false, true, true, false], MON).is_err(), "the days do not move under the variant");
        assert!(a.restore_week_skip(MON + 7 * DAY, &tz).unwrap());
        assert_eq!((a.program().unwrap().unwrap(), a.schedule().unwrap().unwrap()), (plan, plan_week), "the plan itself, slot for slot");
        assert!(!leg_lifts(&a).is_empty());
    }

    #[test]
    fn for_good_without_the_legs_is_a_new_week_on_the_same_weekdays() {
        let mut a = store(FOUR);
        let tz = TimeZone::UTC;
        let before = a.program().unwrap().unwrap();
        a.set_skip(SkipPart::Legs, SkipFor::Always, MON + DAY, &tz).unwrap();
        // Changed 2026-12-06 (was: no slot of a leg muscle): the hinge is filed under the
        // hamstrings and is kept, for the lower back.
        assert_eq!(leg_lifts(&a), Vec::<String>::new(), "no leg lift is left");
        assert_eq!(trains(&a), FOUR, "the same four weekdays train");
        let after = a.program().unwrap().unwrap();
        assert!(after.params.adapt);
        assert!(after.days.iter().flat_map(|d| &d.slots).all(|s| !after.params.leaves_out(by_id(&s.exercise_id).unwrap())));
        assert_eq!(lower_back_days(&a), [1, 4]);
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
        assert!(!leg_lifts(&a).is_empty());
        assert!(a.program().unwrap().unwrap().days.iter().flat_map(|d| &d.slots).all(|s| s.exercise_id != "bw-superman"));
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
        // Changed 2026-12-06 (was: equal), as for the days above: one lift the cap had left out.
        let after = others(&a, SkipPart::Core);
        assert!(kept(&before, &after) && after.len() == before.len() + 1, "{after:?}");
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
        assert!(leg_lifts(&a).is_empty() && muscles(&a).iter().all(|m| *m != MuscleGroup::Core));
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
        assert!(leg_lifts(&a).is_empty() && muscles(&a).iter().all(|m| *m != MuscleGroup::Core));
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
    // ── The owner's week with a part left out (2026-12-06) ──
    //
    // His situation: the MWM-989 with a pair of 10s and a pair of 20s (the store's gear), four
    // days a week, a beginner, six lifts a day at most, as the first run builds it.

    fn owner(goal: &str, seed: i64) -> Avex {
        drawn(FOUR, goal, "beginner", seed)
    }

    /// (group, sets a week) as Profile's "Sets per muscle" counts them, with the core.
    fn weekly(a: &Avex) -> std::collections::BTreeMap<MuscleGroup, u32> {
        let mut out = std::collections::BTreeMap::new();
        for s in a.program().unwrap().unwrap().days.iter().flat_map(|d| d.slots.clone()) {
            *out.entry(by_id(&s.exercise_id).unwrap().muscle).or_insert(0) += s.sets;
        }
        out
    }

    /// What holds whatever is left out: the same four weekdays, no thin or long day, no lift of a
    /// part that is out, nothing his gear or his level cannot do, no muscle over its weekly
    /// ceiling or over its band, and no group that stays given less than the plan gave it.
    fn sound(a: &Avex, full: &Avex, case: &str) {
        let p = a.program().unwrap().unwrap();
        assert_eq!(trains(a), FOUR, "{case}: four days, the weekdays he chose");
        assert_eq!(p.days.len(), 4, "{case}");
        let gear = a.gear().unwrap();
        for d in &p.days {
            assert!((FULL_DAY..=6).contains(&d.slots.len()), "{case}: {} holds {} lifts", d.name, d.slots.len());
            let mut seen = BTreeSet::new();
            assert!(d.slots.iter().all(|s| seen.insert(&s.exercise_id) && seen.len() <= 6), "{case}: a lift twice on {}", d.name);
            for s in &d.slots {
                let def = by_id(&s.exercise_id).unwrap();
                assert!(!p.params.leaves_out(def), "{case}: {} is left out", def.name);
                assert!(library::is_available(def, &library::MWM_GEAR) && def.difficulty != library::Difficulty::Advanced, "{case}: {}", def.name);
                match def.unit {
                    library::ExerciseUnit::Dumbbell => assert!(gear.heaviest_dumbbell().is_some()),
                    library::ExerciseUnit::Plates => assert!(gear.next_up(def.unit, 0.0).is_some()),
                    library::ExerciseUnit::Bodyweight => {}
                    library::ExerciseUnit::Weight => panic!("{case}: {} needs a barbell", def.name),
                }
                assert!((2..=3).contains(&s.sets), "{case}: {} x {}", def.name, s.sets);
            }
            let minutes = crate::session::estimate_minutes(&crate::program::to_day_plans(&[GeneratedDay {
                key: d.day_key.clone(), name: d.name.clone(), word: d.word.clone(), accent_hex: d.accent_hex.clone(), archetype: d.archetype.clone(),
                exercises: d.slots.iter().map(|s| crate::program::GeneratedExercise { lib_id: s.exercise_id.clone(), sets: s.sets, reps: s.reps.clone() }).collect(),
            }])[0], crate::session::default_rest_seconds);
            assert!((25..=45).contains(&minutes), "{case}: {} is about {minutes} min", d.name);
        }
        let (now, before) = (weekly(a), weekly(full));
        for (m, n) in &now {
            assert!(*n <= crate::volume::weekly_cap(*m), "{case}: {m:?} {n} sets");
        }
        let out = &p.params.skip_muscles;
        for (name, ms, _, high) in crate::stats::MUSCLE_GROUPS {
            if ms.iter().any(|m| out.contains(m)) { continue; }
            let of = |w: &std::collections::BTreeMap<MuscleGroup, u32>| ms.iter().map(|m| w.get(m).copied().unwrap_or(0)).sum::<u32>();
            assert!(of(&now) <= high, "{case}: {name} {} sets over {high}", of(&now));
            assert!(of(&now) >= of(&before), "{case}: {name} {} sets, the plan gave {}", of(&now), of(&before));
        }
        if !out.contains(&MuscleGroup::Core) {
            assert_eq!(now.get(&MuscleGroup::Core), before.get(&MuscleGroup::Core), "{case}: the core keeps its sets");
        }
    }

    /// What the legs left out adds to [`sound`]: push and pull days, so no muscle on two days
    /// running and each one twice a week inside its band; the lower back twice, two sets each, a
    /// hinge and an extension, never on days next to each other; the core twice, elsewhere.
    fn sound_without_the_legs(a: &Avex, case: &str) {
        let p = a.program().unwrap().unwrap();
        assert_eq!(p.days.iter().map(|d| d.day_key.as_str()).collect::<Vec<_>>(), ["push-a", "pull-a", "push-b", "pull-b"], "{case}");
        assert_eq!(leg_lifts(a), Vec::<String>::new(), "{case}");
        let of_day = |d: &ProgramDay| -> BTreeSet<MuscleGroup> { d.slots.iter().filter(|s| !library::trains_lower_back(&s.exercise_id)).map(|s| muscle_of(s).unwrap()).collect() };
        for w in p.days.windows(2) {
            assert!(of_day(&w[0]).is_disjoint(&of_day(&w[1])), "{case}: {} and {} share a muscle", w[0].name, w[1].name);
        }
        for m in crate::splits::UPPER.into_iter().filter(|m| !p.params.skip_muscles.contains(m)) {
            assert_eq!(p.days.iter().filter(|d| of_day(d).contains(&m)).count(), 2, "{case}: {m:?} twice a week");
        }
        let lower_back: Vec<(usize, &ProgramSlot)> = p.days.iter().enumerate()
            .flat_map(|(i, d)| d.slots.iter().filter(|s| library::trains_lower_back(&s.exercise_id)).map(move |s| (i, s))).collect();
        assert_eq!(lower_back.iter().map(|(i, s)| (*i, s.exercise_id.as_str(), s.sets)).collect::<Vec<_>>(),
            [(1, "db-romanian-deadlift", 2), (3, "bw-superman", 2)], "{case}");
        assert_eq!(lower_back_days(a), [1, 4], "{case}: Tuesday and Friday");
        for (i, s) in &lower_back {
            assert_eq!(p.days[*i].slots.last().unwrap().exercise_id, s.exercise_id, "{case}: after everything that leans on the back");
        }
        let now = weekly(a);
        for (name, ms, low, high) in crate::stats::MUSCLE_GROUPS {
            if ms.iter().any(|m| p.params.skip_muscles.contains(m)) { continue; }
            let n: u32 = ms.iter().map(|m| now.get(m).copied().unwrap_or(0)).sum();
            assert!((low..=high).contains(&n), "{case}: {name} {n} sets, outside {low} to {high}");
        }
        if !p.params.skip_muscles.contains(&MuscleGroup::Core) {
            let core: Vec<usize> = p.days.iter().enumerate().filter(|(_, d)| of_day(d).contains(&MuscleGroup::Core)).map(|(i, _)| i).collect();
            assert_eq!((core, now[&MuscleGroup::Core]), (vec![0, 2], 4), "{case}: the core on the push days");
        }
        if !p.params.skip_muscles.contains(&MuscleGroup::Biceps) {
            // Compound first: one curl and one triceps lift a day, not two of each (the push
            // days keep their second triceps lift when there is no core lift to take its place).
            let triceps = if p.params.skip_muscles.contains(&MuscleGroup::Core) { 8 } else { 4 };
            assert_eq!((now[&MuscleGroup::Biceps], now[&MuscleGroup::Triceps]), (4, triceps), "{case}");
        }
    }

    #[test]
    fn the_owners_week_stays_sound_whatever_is_left_out_and_for_how_long() {
        use SkipPart::{Arms, Core, Legs};
        let tz = TimeZone::UTC;
        let cases: [&[SkipPart]; 7] = [&[Legs], &[Arms], &[Core], &[Legs, Arms], &[Legs, Core], &[Arms, Core], &[Legs, Arms, Core]];
        for goal in ["build_muscle", "get_stronger"] {
            for seed in [1, 7, 42, 2026] {
                let full = owner(goal, seed);
                sound(&full, &full, "nothing out");
                for parts in cases {
                    for how in [SkipFor::Always, SkipFor::Week] {
                        let case = format!("{goal} seed {seed}: {} {how:?}", codes(parts));
                        let mut a = owner(goal, seed);
                        let plan = a.program().unwrap().unwrap();
                        for p in parts {
                            a.set_skip_for(*p, how, 7, MON, &tz).unwrap();
                        }
                        sound(&a, &full, &case);
                        if parts.contains(&Legs) { sound_without_the_legs(&a, &case); }
                        if how == SkipFor::Week {
                            // The days over, the plan itself is back.
                            assert!(a.restore_week_skip(MON + 7 * DAY, &tz).unwrap(), "{case}");
                            assert_eq!(a.program().unwrap().unwrap(), plan, "{case}");
                        }
                    }
                }
            }
        }
    }

    #[test]
    fn without_the_arms_the_upper_days_take_a_compound_and_give_it_back() {
        let tz = TimeZone::UTC;
        let mut a = owner("build_muscle", 7);
        let plan = a.program().unwrap().unwrap();
        let before = others(&a, SkipPart::Arms);
        a.set_skip(SkipPart::Arms, SkipFor::Always, MON, &tz).unwrap();
        let p = a.program().unwrap().unwrap();
        let after = others(&a, SkipPart::Arms);
        assert!(kept(&before, &after), "every other lift is the one the plan had");
        // Each upper day lost a curl and a triceps lift and holds five lifts, not four: a second
        // back lift came in. The lower days did not move.
        let new: Vec<&(String, String, String, u32, String)> = after.iter().filter(|s| !before.contains(s)).collect();
        assert_eq!(new.iter().map(|s| (s.0.as_str(), by_id(&s.2).unwrap().muscle)).collect::<Vec<_>>(), [("upper-a", MuscleGroup::Back), ("upper-b", MuscleGroup::Back)]);
        assert_eq!(p.days.iter().map(|d| d.slots.len()).collect::<Vec<_>>(), [5, 6, 5, 6]);
        let lifts = |d: &ProgramDay| d.slots.iter().map(|s| (s.slot_key.clone(), s.exercise_id.clone(), s.sets, s.reps.clone())).collect::<Vec<_>>();
        assert_eq!((lifts(&p.days[1]), lifts(&p.days[3])), (lifts(&plan.days[1]), lifts(&plan.days[3])));
        // Back in the plan: the arm lifts return and what came in for them goes.
        a.set_skip(SkipPart::Arms, SkipFor::No, MON + DAY, &tz).unwrap();
        let back = a.program().unwrap().unwrap();
        assert_eq!(others(&a, SkipPart::Arms), before);
        assert_eq!(back.days.iter().map(|d| d.slots.len()).collect::<Vec<_>>(), [6, 6, 6, 6]);
    }

    #[test]
    fn a_lower_back_lift_swaps_for_a_lower_back_lift() {
        let tz = TimeZone::UTC;
        let mut a = owner("build_muscle", 7);
        a.set_skip(SkipPart::Legs, SkipFor::Always, MON, &tz).unwrap();
        let p = a.program().unwrap().unwrap();
        let slot = |id: &str| p.days.iter().flat_map(|d| &d.slots).find(|s| s.exercise_id == id).unwrap().slot_key.clone();
        let ids = |v: Vec<&'static library::ExerciseDef>| v.into_iter().map(|d| d.id).collect::<Vec<_>>();
        // The hinge is not swapped for a leg curl, nor the extension for a pulldown.
        assert_eq!(ids(a.swap_options(None, &slot("db-romanian-deadlift")).unwrap()), ["bw-superman", "bw-good-morning"]);
        assert_eq!(ids(a.swap_options(None, &slot("bw-superman")).unwrap()), ["db-romanian-deadlift", "bw-good-morning"]);
        a.swap(None, &slot("db-romanian-deadlift"), "bw-good-morning", crate::avex::SwapScope::EveryWeek, MON).unwrap();
        assert!(a.swap(None, &slot("bw-superman"), "mwm-wide-lat-pulldown", crate::avex::SwapScope::EveryWeek, MON).is_err());
        // The coach's swaps for them stay there too.
        let read = a.coach_read(MON, &tz).unwrap();
        for s in read.snap.program.iter().flat_map(|d| &d.slots).filter(|s| library::trains_lower_back(&s.exercise_id)) {
            assert!(s.swap_candidate_ids.iter().all(|c| library::trains_lower_back(c)), "{}: {:?}", s.name, s.swap_candidate_ids);
        }
        // With the legs in the plan the hinge is a hamstring lift, swapped for one.
        let b = owner("build_muscle", 7);
        let bp = b.program().unwrap().unwrap();
        let key = bp.days.iter().flat_map(|d| &d.slots).find(|s| s.exercise_id == "db-romanian-deadlift").unwrap().slot_key.clone();
        assert!(ids(b.swap_options(None, &key).unwrap()).contains(&"leg-curl"));
    }

    /// A plan left without the legs before 2026-12-06 is Kotlin's upper-body week: no core, no
    /// lower back, two curls and two triceps lifts a day. Asked for again, it is made whole, and
    /// every lift that stays is the one it had.
    #[test]
    fn a_plan_left_without_the_legs_by_the_old_rule_is_made_whole_when_asked_again() {
        let tz = TimeZone::UTC;
        let mut a = Avex::open_in_memory().unwrap();
        let mut params = GenerationParams::new(4);
        params.experience = "beginner".into();
        params.max_lifts = Some(6);
        params.skip_muscles = LEGS.into_iter().collect();
        let made = generator::generate(&params, &a.gear().unwrap(), &Preferences::default(), 7);
        a.save_program(&params, &Preferences::default(), 7, &made, MON).unwrap();
        a.set_schedule(&on_days(FOUR, &made), MON).unwrap();
        // As a store from before 2026-12-06 holds it: no `adapt` key in the params at all.
        assert_eq!(a.conn.execute("UPDATE program SET params = json_remove(params, '$.adapt')", []).unwrap(), 1);
        assert!(!a.program().unwrap().unwrap().params.adapt);
        assert_eq!(a.skips().unwrap().legs, SkipFor::Always);
        assert!(lower_back_days(&a).is_empty() && !muscles(&a).contains(&MuscleGroup::Core), "the old week");
        let old = a.program().unwrap().unwrap();
        let slots = |p: &Program| p.days.iter().flat_map(|d| d.slots.iter().map(|s| (d.day_key.clone(), s.slot_key.clone(), s.exercise_id.clone(), s.sets, s.reps.clone())).collect::<Vec<_>>()).collect::<Vec<_>>();
        a.set_skip(SkipPart::Legs, SkipFor::Always, MON + DAY, &tz).unwrap();
        let new = a.program().unwrap().unwrap();
        assert!(new.params.adapt && new.uid != old.uid);
        let (was, now) = (slots(&old), slots(&new));
        let stayed: Vec<_> = now.iter().filter(|s| was.contains(s)).cloned().collect();
        assert!(kept(&stayed, &was), "what stays is what the plan had");
        assert_eq!((stayed.len(), now.len()), (was.len() - 4, was.len()), "a second arm lift a day gave its place to the trunk");
        sound_without_the_legs(&a, "the old plan, asked again");
        // Asked once more, nothing moves.
        a.set_skip(SkipPart::Legs, SkipFor::Always, MON + 2 * DAY, &tz).unwrap();
        assert_eq!(a.program().unwrap().unwrap().uid, new.uid);
    }

    /// The owner's weeks, printed (`cargo test -p relay-gym prints_the_owners -- --nocapture`).
    #[test]
    fn prints_the_owners_weeks_with_parts_left_out() {
        use SkipPart::{Arms, Core, Legs};
        let tz = TimeZone::UTC;
        let show = |a: &Avex, title: &str| {
            let (p, week) = (a.program().unwrap().unwrap(), a.schedule().unwrap().unwrap());
            println!("\n=== {title} ===");
            for (i, key) in week.iter().enumerate().filter(|(_, k)| !k.is_empty()) {
                let d = p.days.iter().find(|d| &d.day_key == key).unwrap();
                println!("{} · {}", ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"][i], d.name);
                for s in &d.slots {
                    let def = by_id(&s.exercise_id).unwrap();
                    let filed = if library::trains_lower_back(def.id) { "Lower back".to_string() } else { def.muscle.display_name().to_string() };
                    println!("  {:<26} {} x {:<7} {}", def.name, s.sets, s.reps, filed);
                }
            }
            println!("sets a week: {}", weekly(a).iter().map(|(m, n)| format!("{} {n}", m.display_name())).collect::<Vec<_>>().join(", "));
        };
        let with = |parts: &[SkipPart], how: SkipFor| {
            let mut a = owner("build_muscle", 7);
            for p in parts { a.set_skip_for(*p, how, 7, MON, &tz).unwrap(); }
            a
        };
        show(&owner("build_muscle", 7), "the plan");
        show(&with(&[Legs], SkipFor::Always), "legs out for good");
        show(&with(&[Legs], SkipFor::Week), "legs out for 7 days");
        show(&with(&[Arms], SkipFor::Always), "arms out for good");
        show(&with(&[Core], SkipFor::Always), "core out for good");
        show(&with(&[Legs, Arms], SkipFor::Always), "legs and arms out for good");
        assert_eq!(with(&[Legs], SkipFor::Always).program().unwrap().unwrap().days.len(), 4);
    }
}

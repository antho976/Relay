//! Stage 2: the week's schedule, the Gear page's writes, and the program day as the workout
//! screen draws it, each planned set with a target (RS_STORE.md, "As built: stage 2 API").

use super::read::{LiftSession, LoggedExercise, LoggedSet, ProgramDay};
use super::records::stamp;
use super::workout::{draft_list, draft_swaps, pref_of, ExercisePref};
use super::write::{low_reps, Load};
use super::{invalid, Avex, Result, SessionId};
use crate::gear::LOAD_EPS_LB;
use crate::library::{self, ExerciseUnit, MuscleGroup};
use crate::units::trim_decimal;
use rusqlite::{params, OptionalExtension};

/// The setting the weekdays live in: the Kotlin app's key and format (`WeeklySchedule`), seven
/// comma-joined day keys, Monday first, an empty entry a rest day.
pub const SCHEDULE_KEY: &str = "schedule_weekly";

/// Kotlin's `WeeklySchedule.parse`: seven entries, missing ones rest.
pub fn parse_schedule(s: &str) -> [String; 7] {
    let parts: Vec<&str> = if s.is_empty() { Vec::new() } else { s.split(',').collect() };
    std::array::from_fn(|i| parts.get(i).map_or(String::new(), |p| p.trim().to_string()))
}

pub fn encode_schedule(week: &[String; 7]) -> String { week.join(",") }

/// One `dumbbell` row: the weight of one dumbbell and how many pairs of it the owner has.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct DumbbellPair {
    pub weight_lb: f64,
    pub pairs: i64,
}

/// What the input box is filled with for one planned set.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct SetTarget {
    /// An owned load ([`Load::Lb`] one dumbbell, [`Load::Plates`] a whole count, or
    /// [`Load::Bodyweight`]); `None` when the gear has nothing for the lift (no dumbbells at all).
    pub load: Option<Load>,
    /// `None` when the rep text is not a count ("AMRAP") and there is no history.
    pub reps: Option<i32>,
    /// A timed hold's seconds.
    pub duration_seconds: Option<i32>,
}

/// One drill of the day's warm-up (`warmup_item`). Ticks are kept by `uid`.
#[derive(Debug, Clone, PartialEq)]
pub struct WarmupItem {
    pub uid: String,
    pub label: String,
    pub position: i64,
    pub duration_hint: String,
}

/// One card of the workout screen: a program slot (today's swap applied), or a lift added today.
#[derive(Debug, Clone, PartialEq)]
pub struct SlotView {
    /// `None` for a lift added to today's workout from the pool.
    pub slot_key: Option<String>,
    pub position: i64,
    /// What the program names for the slot (the lift itself for an added one).
    pub planned_exercise_id: String,
    /// What is done today: the slot's lift, or today's swap.
    pub exercise_id: String,
    pub swapped_today: bool,
    pub name: String,
    pub unit: ExerciseUnit,
    /// `None` for an id outside the pool (old history).
    pub muscle: Option<MuscleGroup>,
    /// The library's one-line note and form cue.
    pub library_note: String,
    pub form_cue: Option<String>,
    pub timed: bool,
    pub sets: u32,
    pub reps: String,
    /// The coach's prescribed technique on the slot.
    pub cue: String,
    pub source: String,
    pub locked: bool,
    /// The slot's lift before an every-week swap (the swap sheet's "Back to <lift>"); `None` when
    /// the slot holds what the plan gave it, and for an added lift.
    pub original: Option<String>,
    /// `exercise_pref`: the pinned cue, the standing note, liked/disliked and the saved rest.
    pub pref: ExercisePref,
    /// The lift's last finished session before today's workout (date and sets).
    pub last: Option<LiftSession>,
    /// The hint the input box prints for each planned set: last time's working set at that index.
    pub beat: Vec<Option<LoggedSet>>,
    /// One per planned set, from the coach ([`crate::coach::plan_lift`]).
    pub targets: Vec<SetTarget>,
    /// The coach's reason for today's targets ("keep this weight, and reach 12 reps on every set").
    pub target_reason: String,
    /// The card's accent cue ("try 20 lb", "try 11 reps"); `None` when today repeats last time.
    pub target_cue: Option<String>,
    /// The range today's reps are drawn from, widened at a fixed weight ("12-15"); `None` when the
    /// rep text is not a range.
    pub target_range: Option<String>,
    /// The last planned set is for as many clean reps as there are ([`crate::coach::LiftPlan::all_out`]).
    pub all_out: bool,
    /// Today's logged exercise, when one exists (sets, its note, skipped, effort).
    pub logged: Option<LoggedExercise>,
    pub skipped: bool,
    pub finished_early: bool,
    /// Skipped by the last time fit (its Undo puts it back).
    pub fit_skipped: bool,
}

#[derive(Debug, Clone, PartialEq)]
pub struct DayView {
    pub day: ProgramDay,
    /// The open workout, when it is on this day.
    pub session: Option<SessionId>,
    pub slots: Vec<SlotView>,
    pub warmup: Vec<WarmupItem>,
    pub warmup_done: Vec<String>,
    /// The minutes of the time fit in force, if any.
    pub fit_minutes: Option<i64>,
    /// The open workout's warm-up page is done ([`Avex::complete_warmup`]).
    pub lifting: bool,
    /// The lift the open workout's screen shows ([`Avex::set_open_lift`]).
    pub open_lift: Option<String>,
}

/// The day's drills by rule, as Kotlin's `DayWarmupBuilder` builds them when the owner wrote none:
/// [`crate::warmup::day_warmup`] over the lifts in order, skipped ones left out (`rebuildWarmupProtocol`).
/// Each drill is ticked by its rule id ("raise-upper", "cat-cow"), its dose the hint.
pub fn rule_warmup(slots: &[SlotView]) -> Vec<WarmupItem> {
    let lifts: Vec<crate::warmup::WarmupLift> = slots.iter().filter(|s| !s.skipped).filter_map(|s| {
        let muscle = s.muscle?;
        Some(crate::warmup::WarmupLift {
            id: s.exercise_id.clone(), name: s.name.clone(), muscle, unit: s.unit,
            is_compound: library::by_id(&s.exercise_id).is_some_and(|d| !d.pattern().is_isolation()),
            working_lb: None, target_reps: crate::warmup::min_reps_of(&s.reps),
        })
    }).collect();
    crate::warmup::day_warmup(&lifts, None).drills().enumerate().map(|(i, d)| WarmupItem {
        uid: d.id.clone(), label: d.name.clone(), position: i as i64, duration_hint: d.prescription.clone(),
    }).collect()
}

/// Avex RS's warm-up for a home gym, in place of [`rule_warmup`] (which stays Kotlin's): a few
/// minutes of easy movement with plain names matched to the day's muscles, then light ramp-up
/// sets of the day's first loaded lift in the owner's units ("1 plate × 8", "10 lb × 8"), at most
/// two and only at loads the gear has. Short enough to fit the page without scrolling. Uids start
/// `home-` so a tick never meets a Kotlin drill's.
pub fn home_warmup(slots: &[SlotView], gear: &crate::gear::Gear) -> Vec<WarmupItem> {
    use MuscleGroup as M;
    let live: Vec<&SlotView> = slots.iter().filter(|s| !s.skipped).collect();
    let has = |ms: &[M]| live.iter().any(|s| s.muscle.is_some_and(|m| ms.contains(&m)));
    let upper = has(&[M::Chest, M::Back, M::Shoulders, M::RearDelts, M::Biceps, M::Triceps]);
    let lower = has(&[M::Quads, M::Hamstrings, M::Glutes, M::Calves]);
    let mut items: Vec<(String, String, String)> = vec![("home-march".into(), "March in place".into(), "2 min easy".into())];
    let mut add = |id: &str, label: &str, hint: &str| items.push((format!("home-{id}"), label.into(), hint.into()));
    match (upper, lower) {
        (true, false) => {
            add("arm-circles", "Arm circles", "10 forward, 10 back");
            add("wall-push-ups", "Wall push-ups", "10 reps");
        }
        (false, true) => {
            add("squats", "Bodyweight squats", "10 reps");
            add("leg-swings", "Leg swings", "10 each leg");
        }
        _ => {
            add("arm-circles", "Arm circles", "10 forward, 10 back");
            add("squats", "Bodyweight squats", "10 reps");
        }
    }
    if let Some(s) = live.iter().find(|s| matches!(s.unit, ExerciseUnit::Plates | ExerciseUnit::Dumbbell | ExerciseUnit::Weight)) {
        let work_lb = match s.targets.first().and_then(|t| t.load) {
            Some(Load::Plates(n)) => Some(n * gear.plate_lb),
            Some(Load::Lb(lb)) => Some(lb),
            _ => None,
        };
        for (k, (lb, reps)) in home_ramp(s.unit, work_lb, gear).into_iter().enumerate() {
            let load = match s.unit {
                ExerciseUnit::Plates => {
                    let n = (lb / gear.plate_lb).round();
                    format!("{} plate{}", crate::units::format_plate_count(n), if n == 1.0 { "" } else { "s" })
                }
                _ => format!("{} lb", trim_decimal(lb)),
            };
            add(&format!("ramp-{k}"), &format!("{}, light", s.name), &format!("{load} × {reps}"));
        }
    }
    items.into_iter().enumerate().map(|(i, (uid, label, hint))| WarmupItem { uid, label, position: i as i64, duration_hint: hint }).collect()
}

/// The ramp-up sets before a working load of `work_lb`: about half for 8, then about three
/// quarters for 4 when that is a load of its own, each the owned load at or under it and lighter
/// than the work. None for no load or one too light to step under.
pub fn home_ramp(unit: ExerciseUnit, work_lb: Option<f64>, gear: &crate::gear::Gear) -> Vec<(f64, i32)> {
    let Some(work) = work_lb.filter(|w| *w > 0.0) else { return Vec::new() };
    let at_most = |lb: f64| -> Option<f64> {
        match unit {
            ExerciseUnit::Weight => { let r = (lb / 5.0).floor() * 5.0; (r >= 5.0).then_some(r) }
            _ => if gear.is_available(unit, lb) { Some(lb) } else { gear.next_down(unit, lb + LOAD_EPS_LB) },
        }
    };
    let mut out: Vec<(f64, i32)> = Vec::new();
    for (frac, reps) in [(0.5, 8), (0.75, 4)] {
        let Some(lb) = at_most(work * frac) else { continue };
        if lb < work - LOAD_EPS_LB && out.last().is_none_or(|p| lb > p.0 + LOAD_EPS_LB) { out.push((lb, reps)); }
    }
    out
}

/// One planned set's target from the coach's plan ([`crate::coach::plan_lift`]): its load as the
/// store writes loads, its reps, and a timed hold's seconds (last time's at this set, else the low
/// end of the hold's range).
fn set_target(c: &crate::coach::SetPlan, unit: ExerciseUnit, reps_text: &str, index: usize, last_working: &[LoggedSet]) -> SetTarget {
    use crate::coach::TargetLoad;
    let load = c.load.map(|l| match l {
        TargetLoad::Lb(lb) => Load::Lb(lb),
        TargetLoad::Plates(n) => Load::Plates(n as f64),
        TargetLoad::Bodyweight => Load::Bodyweight,
    });
    let held = last_working.get(index).or(last_working.last()).and_then(|p| p.duration_seconds);
    let seconds = held.or_else(|| reps_text.trim().strip_suffix('s').and_then(|t| crate::session::numeric_range(t.trim())).map(|(lo, _)| lo as i32));
    let reps = c.reps.or_else(|| low_reps(reps_text));
    SetTarget { load: if unit == ExerciseUnit::Bodyweight { Some(Load::Bodyweight) } else { load }, reps, duration_seconds: seconds }
}

/// The library's facts for any id: the pool, else the Kotlin name tables, else the id made readable.
pub(crate) fn facts(id: &str) -> (String, ExerciseUnit, Option<MuscleGroup>, String, Option<String>, bool) {
    match library::by_id(id) {
        Some(d) => (d.name.into(), d.unit, Some(d.muscle), d.note.into(), d.form_cue.map(Into::into), d.timed),
        None => (
            library::display_name(id).map_or_else(|| library::humanize_id(id), Into::into),
            library::unit_of(id).unwrap_or(ExerciseUnit::Dumbbell), None, String::new(), None, false,
        ),
    }
}

/// The day the plan has stood since, `YYYY-MM-DD`, when it was read from the history
/// ([`Avex::adopt_week_from_history`]); empty or absent, the first program's day is used.
pub const PLAN_SINCE_KEY: &str = "plan_since";

/// The week a history was trained on: each program day on the weekday it was most often done,
/// the busiest pairing placed first and no weekday given twice. `done` is every finished workout
/// of the stretch read as (day key, weekday with Monday 0). `None` unless every program day finds
/// a weekday of its own: a day never trained in the stretch cannot be placed, and half a week is
/// worse than asking.
pub fn week_from_history(days: &[String], done: &[(String, usize)]) -> Option<[String; 7]> {
    let mut counts: Vec<(usize, usize, usize)> = Vec::new(); // (count, day index, weekday)
    for (d, key) in days.iter().enumerate() {
        for wd in 0..7 {
            let n = done.iter().filter(|(k, w)| k == key && *w == wd).count();
            if n > 0 {
                counts.push((n, d, wd));
            }
        }
    }
    // Most often first; ties to the earlier program day, then the earlier weekday.
    counts.sort_by(|a, b| b.0.cmp(&a.0).then(a.1.cmp(&b.1)).then(a.2.cmp(&b.2)));
    let mut week: [String; 7] = Default::default();
    let mut placed = vec![false; days.len()];
    for (_, d, wd) in counts {
        if !placed[d] && week[wd].is_empty() {
            week[wd] = days[d].clone();
            placed[d] = true;
        }
    }
    (!days.is_empty() && placed.iter().all(|p| *p)).then_some(week)
}

impl Avex {
    /// The weekly schedule the history itself shows ([`week_from_history`]) over the eight weeks up
    /// to the newest finished workout of the active program's days, for a store that has a program
    /// and workouts but no weekdays (a backup from an app that trained "next day up"). Read only.
    ///
    /// With the week, the day of the first workout it was read from: the plan is taken to have
    /// stood since then ([`Avex::adopt_week_from_history`]).
    pub fn schedule_from_history(&self, tz: &jiff::tz::TimeZone) -> Result<Option<([String; 7], jiff::civil::Date)>> {
        let Some(p) = self.program()? else { return Ok(None) };
        let days: Vec<String> = p.days.iter().map(|d| d.day_key.clone()).collect();
        let rows: Vec<(String, i64)> = self.conn.prepare_cached(
            "SELECT day_key, started_at FROM session
             WHERE finished_at IS NOT NULL AND is_untracked = 0 AND deleted = 0
               AND started_at >= (SELECT MAX(started_at) FROM session WHERE finished_at IS NOT NULL AND is_untracked = 0 AND deleted = 0) - 56 * 86400000",
        )?.query_map([], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
        let dated: Vec<(String, jiff::civil::Date)> = rows.into_iter().filter(|(k, _)| days.contains(k)).filter_map(|(k, at)| {
            Some((k, jiff::Timestamp::from_millisecond(at).ok()?.to_zoned(tz.clone()).date()))
        }).collect();
        let done: Vec<(String, usize)> = dated.iter().map(|(k, d)| (k.clone(), d.weekday().to_monday_zero_offset() as usize)).collect();
        let first = dated.iter().map(|(_, d)| *d).min();
        Ok(week_from_history(&days, &done).zip(first))
    }

    /// A store with a program and workouts but no weekdays takes the week its history shows:
    /// the schedule is written, and [`PLAN_SINCE_KEY`] says the plan has stood since the first
    /// workout the week was read from, so the calendar and the "N of M planned" counts hold the
    /// earlier days against it too (without it they start at the day the program row was made,
    /// the day of the import). Returns the week it set, `None` when it had one or none could be
    /// read. A schedule written later ([`Avex::set_schedule`]) clears the key: a week picked by
    /// hand is not held against days trained before it.
    pub fn adopt_week_from_history(&mut self, tz: &jiff::tz::TimeZone, now: i64) -> Result<Option<[String; 7]>> {
        if self.schedule()?.is_some() {
            return Ok(None);
        }
        let Some((week, first)) = self.schedule_from_history(tz)? else { return Ok(None) };
        self.set_schedule(&week, now)?;
        self.set_setting(PLAN_SINCE_KEY, &first.to_string(), now)?;
        Ok(Some(week))
    }

    /// Writes the weekly schedule: `schedule_weekly` in Kotlin's format, and each active-program
    /// day's `weekday` (1 = Monday) to the first weekday naming its key, null when none does. One
    /// transaction, so the two never disagree.
    pub fn set_schedule(&mut self, week: &[String; 7], now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        Avex::put_schedule_in(&tx, week, now, false)?;
        tx.commit()?;
        Ok(())
    }

    /// The schedule written on a connection (the caller's transaction). `same_days` is for a plan
    /// made again on the weekdays it already had (a body part left out, `skip.rs`): the week has
    /// stood since it did, so [`PLAN_SINCE_KEY`] is kept.
    pub(super) fn put_schedule_in(tx: &rusqlite::Connection, week: &[String; 7], now: i64, same_days: bool) -> Result<()> {
        Avex::set_setting_in(tx, SCHEDULE_KEY, &encode_schedule(week), now)?;
        // A week read from the history stood since its first workout; this one stands from now.
        let held: Option<String> = tx.prepare_cached("SELECT value FROM settings WHERE key = ?1")?.query_row([PLAN_SINCE_KEY], |r| r.get(0)).optional()?;
        if !same_days && held.is_some_and(|v| !v.is_empty()) {
            Avex::set_setting_in(tx, PLAN_SINCE_KEY, "", now)?;
        }
        let days: Vec<(i64, String)> = tx.prepare_cached(
            "SELECT pd.id, pd.day_key FROM program_day pd JOIN program p ON p.id = pd.program_id
             WHERE p.id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1) AND p.deleted = 0 AND pd.deleted = 0",
        )?.query_map([], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?;
        for (id, key) in days {
            let weekday = week.iter().position(|k| !k.is_empty() && *k == key).map(|i| i as i64 + 1);
            tx.prepare_cached(&format!("UPDATE program_day SET weekday = ?1, {} WHERE id = ?2 AND weekday IS NOT ?1", stamp("?3")))?
                .execute(params![weekday, id, now])?;
        }
        Ok(())
    }

    /// `schedule_weekly`, parsed; `None` when the store has none.
    pub fn schedule(&self) -> Result<Option<[String; 7]>> {
        Ok(self.setting(SCHEDULE_KEY)?.map(|s| parse_schedule(&s)))
    }

    /// Every owned dumbbell weight with its pair count, lightest first.
    pub fn dumbbell_pairs(&self) -> Result<Vec<DumbbellPair>> {
        Ok(self.conn.prepare_cached("SELECT weight_lb, pairs FROM dumbbell WHERE deleted = 0 ORDER BY weight_lb")?
            .query_map([], |r| Ok(DumbbellPair { weight_lb: r.get(0)?, pairs: r.get(1)? }))?.collect::<rusqlite::Result<_>>()?)
    }

    /// The Gear page's "Bought them": one more pair at `lb`. A weight already owned gains a pair; a
    /// removed row comes back with one; a new weight is a row under the derived uid `db:<lb>`.
    pub fn add_dumbbells(&mut self, lb: f64, now: i64) -> Result<()> {
        if !lb.is_finite() || lb <= 0.0 { return invalid("A dumbbell weighs more than zero"); }
        let tx = self.conn.transaction()?;
        let row: Option<(i64, bool)> = tx.prepare_cached("SELECT id, deleted FROM dumbbell WHERE ABS(weight_lb - ?1) < ?2")?
            .query_row(params![lb, LOAD_EPS_LB], |r| Ok((r.get(0)?, r.get(1)?))).optional()?;
        match row {
            Some((id, false)) => tx.prepare_cached(&format!("UPDATE dumbbell SET pairs = pairs + 1, {} WHERE id = ?1", stamp("?2")))?.execute(params![id, now])?,
            Some((id, true)) => tx.prepare_cached(&format!("UPDATE dumbbell SET deleted = 0, pairs = 1, {} WHERE id = ?1", stamp("?2")))?.execute(params![id, now])?,
            None => tx.prepare_cached("INSERT INTO dumbbell (uid, weight_lb, pairs, updated_at) VALUES (?1, ?2, 1, ?3)")?
                .execute(params![format!("db:{}", trim_decimal(lb)), lb, now])?,
        };
        tx.commit()?;
        Ok(())
    }

    /// The Gear page's "Remove": the pairs at `lb` are no longer owned (the row is kept, marked
    /// deleted, so the change syncs and [`Self::add_dumbbells`] brings it back). A weight not owned
    /// is refused.
    pub fn remove_dumbbells(&mut self, lb: f64, now: i64) -> Result<()> {
        let n = self.conn.prepare_cached(&format!("UPDATE dumbbell SET deleted = 1, {} WHERE deleted = 0 AND ABS(weight_lb - ?1) < ?3", stamp("?2")))?
            .execute(params![lb, now, LOAD_EPS_LB])?;
        if n == 0 { return invalid("That pair is not on the rack"); }
        Ok(())
    }

    /// The stack's height in plates (`stack_plates`); `None` writes it back to unset (an empty value,
    /// which `gear()` reads as unset), since a setting row is never erased.
    pub fn set_stack_plates(&mut self, plates: Option<u32>, now: i64) -> Result<()> {
        if plates == Some(0) { return invalid("The stack holds at least one plate"); }
        self.set_setting("stack_plates", &plates.map_or(String::new(), |n| n.to_string()), now)
    }

    /// Every finished, tracked session's start: what the layoff reading reads.
    pub fn finished_session_starts(&self) -> Result<Vec<i64>> {
        Ok(self.conn.prepare_cached("SELECT started_at FROM session WHERE deleted = 0 AND finished_at IS NOT NULL AND is_untracked = 0 ORDER BY started_at")?
            .query_map([], |r| r.get(0))?.collect::<rusqlite::Result<_>>()?)
    }

    /// A lift's earlier session as the coach reads it: its sets, the exercise's effort rating
    /// (`logged_exercise.difficulty`), skipped, and the session's type.
    pub fn bout_of(&self, exercise_id: &str, l: &LiftSession) -> Result<crate::progression::Bout> {
        let (difficulty, skipped, session_type): (Option<String>, bool, String) = self.conn.prepare_cached(
            "SELECT le.difficulty, le.skipped, s.session_type FROM logged_exercise le JOIN session s ON s.id = le.session_id
             WHERE le.session_id = ?1 AND le.exercise_id = ?2 AND le.deleted = 0 ORDER BY le.order_index, le.id LIMIT 1",
        )?.query_row(params![l.session, exercise_id], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?)))?;
        Ok(crate::progression::Bout {
            session_started_at: l.started_at, effort: difficulty.as_deref().and_then(crate::progression::EffortRating::from_code), skipped,
            swapped_name: None, sets: l.sets.iter().map(LoggedSet::prog).collect(), session_type,
            performed_exercise_id: Some(exercise_id.to_string()),
        })
    }

    /// The bout a lift is planned from: the last one, except that one trained in a lighter week
    /// (`deload`, its span) or on an off day ([`crate::coach::off_day`]) is passed over for the one
    /// before it, which is then matched, and why.
    fn base_bout(&self, exercise_id: &str, last: &LiftSession, deload: Option<(i64, i64)>) -> Result<(Option<crate::progression::Bout>, Option<&'static str>)> {
        let bout = self.bout_of(exercise_id, last)?;
        let light = |at: i64| deload.is_some_and(|(from, to)| (from..to).contains(&at));
        let mut before = self.last_session_of(exercise_id, Some(last.session))?;
        if light(last.started_at) {
            while let Some(b) = before.take_if(|b| light(b.started_at)) { before = self.last_session_of(exercise_id, Some(b.session))?; }
            return Ok(match before {
                Some(b) => (Some(self.bout_of(exercise_id, &b)?), Some(crate::coach::AFTER_DELOAD)),
                None => (Some(bout), None),
            });
        }
        let Some(before) = before else { return Ok((Some(bout), None)) };
        let before = self.bout_of(exercise_id, &before)?;
        Ok(if crate::coach::off_day(&before, &bout) { (Some(before), Some(crate::coach::OFF_DAY)) } else { (Some(bout), None) })
    }

    /// Whether the day has warm-up items of its own (`warmup_item`, an import's), which
    /// [`DayView::warmup`] then holds; otherwise it holds the rule's drills ([`rule_warmup`]).
    pub fn has_own_warmup(&self, day_key: &str) -> Result<bool> {
        Ok(self.conn.prepare_cached("SELECT EXISTS (SELECT 1 FROM warmup_item WHERE day_key = ?1 AND deleted = 0)")?
            .query_row([day_key], |r| r.get(0))?)
    }

    /// The program day `day_key` of the active program as the workout screen draws it: each slot
    /// in order with today's swap applied, the library facts the card prints, the lift's last
    /// finished session, last time's set per planned set (the "beat" hint) and the coach's target per
    /// planned set with its reason and cue ([`crate::coach::plan_lift`]). With the open workout on
    /// this day, its logged exercises, skips, finished-early marks, time fit, warm-up ticks and any
    /// lift added today come too, and the workout's start is "now" for the easing after a break
    /// ([`Self::day_with_targets_at`]). `None` when there is no active program or it has no such day.
    pub fn day_with_targets(&self, day_key: &str) -> Result<Option<DayView>> {
        let now = self.active_workout()?.filter(|w| w.session.day_key == day_key).map(|w| w.session.started_at);
        self.day_with_targets_at(day_key, now)
    }

    /// [`Self::day_with_targets`] with "now" given: the layoff ramp, a stale lift's ease and
    /// today's readiness read it (`None` reads none of them: there is no "today"). The day's
    /// intensity pick is the open workout's; the phase is the running deload's, else the training
    /// block's ([`Self::day_phase`]; without "now", the block's). Readiness and the check-in are read
    /// in the owner's zone ([`Self::time_zone`]).
    pub fn day_with_targets_at(&self, day_key: &str, now: Option<i64>) -> Result<Option<DayView>> {
        let Some(program) = self.program()? else { return Ok(None) };
        let Some(day) = program.days.into_iter().find(|d| d.day_key == day_key) else { return Ok(None) };
        let open = self.active_workout()?.filter(|w| w.session.day_key == day_key);
        let session = open.as_ref().map(|w| w.session.id);
        let (swaps, early, fit_skipped, done, fit_minutes) = match &open {
            Some(w) => (
                draft_swaps(&self.conn, w.session.id)?, draft_list(&self.conn, w.session.id, "finished_early")?,
                draft_list(&self.conn, w.session.id, "fit_skipped")?, draft_list(&self.conn, w.session.id, "warmup_done")?,
                w.draft.as_ref().and_then(|d| d.minutes_left),
            ),
            None => Default::default(),
        };
        let lifting = open.as_ref().and_then(|w| w.draft.as_ref()).is_some_and(|d| d.lifting);
        let open_lift = open.as_ref().and_then(|w| w.draft.as_ref()).and_then(|d| d.open_lift.clone());
        let intensity = crate::progression::IntensityIntent::from_code(open.as_ref().map(|w| w.session.intensity.as_str()));
        let mut logged: Vec<LoggedExercise> = open.map(|w| w.exercises).unwrap_or_default();
        let gear = self.gear()?;
        let thresholds = crate::progression::AdaptThresholds::default();
        let gear_thresholds = crate::coach::GearThresholds::default();
        let layoff = match now {
            Some(now) => crate::progression::layoff(&self.finished_session_starts()?, now, 0),
            None => None,
        };
        let (readiness, phase) = match now {
            Some(now) => {
                let tz = self.time_zone()?;
                (self.readiness(now, &tz)?.0, self.day_phase(now, &tz)?)
            }
            None => (None, self.block()?.map(|b| b.phase)),
        };
        let deload = self.last_deload()?;
        let mut slots = Vec::new();
        let card = |slot_key: Option<String>, position: i64, planned: &str, exercise_id: &str, sets: u32, reps: &str,
                        cue: &str, source: &str, locked: bool, original: Option<String>, logged: Option<LoggedExercise>| -> Result<SlotView> {
            let (name, unit, muscle, library_note, form_cue, timed) = facts(exercise_id);
            let last = self.last_session_of(exercise_id, session)?;
            let working: Vec<LoggedSet> = last.as_ref().map(|l| l.sets.iter().filter(|s| !s.is_warmup()).cloned().collect()).unwrap_or_default();
            let n = sets as usize;
            let (bout, repeat) = match &last {
                Some(l) => self.base_bout(exercise_id, l, deload)?,
                None => (None, None),
            };
            let (life_scale, life_note) = match now {
                Some(now) => crate::progression::life_scale(layoff.as_ref(), last.as_ref().map(|l| l.started_at), now),
                None => (1.0, None),
            };
            let day = crate::coach::Day { intensity, readiness: readiness.clone(), phase, life_scale, life_note };
            let compound = !crate::library::pattern_of(exercise_id).is_isolation();
            let plan = crate::coach::plan_lift(&crate::coach::LiftInput { unit, reps_text: reps, last: bout.as_ref(), sets: n, compound, repeat }, &day, &gear, &thresholds, &gear_thresholds);
            Ok(SlotView {
                slot_key, position, planned_exercise_id: planned.into(), exercise_id: exercise_id.into(), swapped_today: planned != exercise_id,
                name, unit, muscle, library_note, form_cue, timed, sets, reps: reps.into(), cue: cue.into(), source: source.into(), locked, original,
                pref: pref_of(&self.conn, exercise_id)?.unwrap_or_default(), last,
                beat: (0..n).map(|i| working.get(i).cloned()).collect(),
                targets: (0..n).map(|i| set_target(plan.sets.get(i).unwrap_or(&plan.sets[0]), unit, reps, i, &working)).collect(),
                target_reason: plan.reason.clone(), target_cue: plan.cue.clone(),
                all_out: plan.all_out && !timed,
                target_range: plan.range.map(|r| if r.min == r.max { r.min.to_string() } else { format!("{}-{}", r.min, r.max) }),
                skipped: logged.as_ref().is_some_and(|l| l.skipped), finished_early: early.iter().any(|e| e == exercise_id),
                fit_skipped: fit_skipped.iter().any(|e| e == exercise_id), logged,
            })
        };
        for s in &day.slots {
            let eff = swaps.get(&s.slot_key).cloned().unwrap_or_else(|| s.exercise_id.clone());
            let mine = logged.iter().position(|l| l.exercise_id == eff).map(|i| logged.remove(i));
            slots.push(card(Some(s.slot_key.clone()), s.position, &s.exercise_id, &eff, s.sets, &s.reps, &s.cue, &s.source, s.locked, s.original_exercise_id.clone(), mine)?);
        }
        let next = slots.len() as i64;
        for (i, l) in logged.into_iter().enumerate() {
            let (sets, reps) = library::by_id(&l.exercise_id).map_or((3, "8-12"), |d| (d.default_sets, d.default_reps));
            let id = l.exercise_id.clone();
            slots.push(card(l.slot_key.clone(), next + i as i64, &id, &id, sets, reps, "", "user", false, None, Some(l))?);
        }
        let stored: Vec<WarmupItem> = self.conn.prepare_cached(
            "SELECT uid, label, position, duration_hint FROM warmup_item WHERE day_key = ?1 AND deleted = 0 ORDER BY position, id",
        )?.query_map([day_key], |r| Ok(WarmupItem { uid: r.get(0)?, label: r.get(1)?, position: r.get(2)?, duration_hint: r.get(3)? }))?
            .collect::<rusqlite::Result<_>>()?;
        let warmup = if stored.is_empty() { rule_warmup(&slots) } else { stored };
        Ok(Some(DayView { day, session, slots, warmup, warmup_done: done, fit_minutes, lifting, open_lift }))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_week_is_read_from_when_each_day_was_trained() {
        let days: Vec<String> = ["push", "pull", "legs"].map(String::from).to_vec();
        let d = |k: &str, wd: usize| (k.to_string(), wd);
        // Mon, Wed, Fri, with a push moved to a Tuesday once and a legs day done on a Saturday.
        let done = [d("push", 0), d("pull", 2), d("legs", 4), d("push", 0), d("pull", 2), d("legs", 5), d("push", 1), d("pull", 2), d("legs", 4)];
        let week = week_from_history(&days, &done).expect("every day was trained");
        assert_eq!(week, ["push", "", "pull", "", "legs", "", ""].map(String::from));
        // Two days most often on the same weekday: the busier pairing keeps it, the other takes its next.
        let done = [d("push", 0), d("push", 0), d("push", 0), d("pull", 0), d("pull", 0), d("pull", 3), d("legs", 4)];
        assert_eq!(week_from_history(&days, &done).unwrap(), ["push", "", "", "pull", "legs", "", ""].map(String::from));
        // A day never trained in the stretch cannot be placed: no week, not half of one.
        assert_eq!(week_from_history(&days, &[d("push", 0), d("pull", 2)]), None);
        assert_eq!(week_from_history(&days, &[]), None);
        assert_eq!(week_from_history(&[], &done), None);
        // Workouts of days the program no longer has are passed over.
        assert_eq!(week_from_history(&days, &[d("push", 0), d("pull", 2), d("legs", 4), d("arms", 6)]).unwrap()[6], "");
    }

    use crate::avex::workout::tests::{set, with_program, DB, STACK};
    use crate::gear::Gear;
    use crate::generator::{GenerationParams, Preferences};
    use crate::program::{GeneratedDay, GeneratedExercise};

    fn owned(gear: &Gear, unit: ExerciseUnit, t: &SetTarget) -> bool {
        match (unit, t.load) {
            (ExerciseUnit::Dumbbell, Some(Load::Lb(lb))) => gear.is_available(unit, lb),
            (ExerciseUnit::Dumbbell, None) => gear.dumbbells().is_empty(),
            (ExerciseUnit::Plates, Some(Load::Plates(n))) => gear.is_available(unit, n * gear.plate_lb),
            (ExerciseUnit::Bodyweight, Some(Load::Bodyweight)) => true,
            _ => false,
        }
    }

    fn logged(weight_lb: Option<f64>, reps: i32) -> LoggedSet {
        LoggedSet {
            id: 0, uid: String::new(), set_index: 0, weight_text: String::new(), weight_lb, plates: None, reps, rpe: None,
            to_failure: false, duration_seconds: None, assisted: false, set_type: None, completed_at: 0, is_pr: false, rested_seconds: None,
        }
    }

    /// The coach's plan for `last` (one earlier bout, no rating), as the store turns it into set `i`.
    fn target(unit: ExerciseUnit, reps: &str, i: usize, last: &[LoggedSet], gear: &Gear) -> SetTarget {
        let bout = (!last.is_empty()).then(|| crate::progression::Bout::new(0, None, last.iter().map(LoggedSet::prog).collect()));
        let plan = crate::coach::plan_lift(&crate::coach::LiftInput { unit, reps_text: reps, last: bout.as_ref(), sets: i + 1, compound: true, repeat: None },
            &crate::coach::Day::default(), gear, &Default::default(), &Default::default());
        set_target(&plan.sets[i], unit, reps, i, last)
    }

    /// The rule as the store uses it, over the whole pool, three gear lists, and history at weights
    /// the owner does not have (15 lb, 12.5, half plates, a thousand pounds, bodyweight on a
    /// dumbbell lift). Replaces the interim rule's test of 2026-12-01: the loads are the coach's now.
    #[test]
    fn the_coachs_targets_never_name_a_load_the_owner_does_not_have() {
        let gears = [
            Gear::default(),
            Gear { dumbbells_lb: vec![10.0, 20.0, 25.0], plate_lb: 15.0, stack_plates: Some(8) },
            Gear { dumbbells_lb: vec![20.0], plate_lb: 12.5, stack_plates: Some(1) },
        ];
        let histories: Vec<Vec<LoggedSet>> = vec![
            vec![],
            vec![logged(Some(15.0), 10), logged(Some(12.5), 8), logged(Some(17.5), 6)],
            vec![logged(Some(82.5), 10), logged(Some(1000.0), 1)],
            vec![logged(None, 20)],
            vec![logged(Some(0.01), 12)],
        ];
        for g in &gears {
            for def in library::POOL {
                for h in &histories {
                    for i in 0..5 {
                        let t = target(def.unit, def.default_reps, i, h, g);
                        assert!(owned(g, def.unit, &t), "{} {:?} with {:?}: {:?}", def.id, g, h.iter().map(|s| s.weight_lb).collect::<Vec<_>>(), t);
                    }
                }
            }
        }
        let g = Gear::default();
        assert_eq!(target(ExerciseUnit::Dumbbell, "8-12", 0, &[], &g), SetTarget { load: Some(Load::Lb(20.0)), reps: Some(8), duration_seconds: None }, "a first time: the starting guess, low end");
        assert_eq!(target(ExerciseUnit::Plates, "10-12", 2, &[], &g).load, Some(Load::Plates(3.0)));
        assert_eq!(target(ExerciseUnit::Bodyweight, "AMRAP", 0, &[], &g).reps, None);
        assert_eq!(target(ExerciseUnit::Bodyweight, "30-60s", 0, &[], &g).duration_seconds, Some(30));
        let last = [logged(Some(20.0), 11), logged(Some(15.0), 9)];
        assert_eq!(target(ExerciseUnit::Dumbbell, "8-12", 1, &last, &g), SetTarget { load: Some(Load::Lb(20.0)), reps: Some(12), duration_seconds: None }, "the top weight, a rep more than its set");
        assert_eq!(target(ExerciseUnit::Dumbbell, "8-12", 3, &last, &g).reps, Some(12), "past last time's sets: the top weight's last one, a rep more");
        assert_eq!(target(ExerciseUnit::Dumbbell, "8-12", 0, &[], &Gear { dumbbells_lb: vec![], ..g }).load, None);
    }

    /// The store end to end: a day holding every lift of the pool, with and without history, the
    /// history written straight into the tables at loads the owner does not have.
    #[test]
    fn day_targets_over_the_whole_pool_are_owned_with_and_without_history() {
        let mut a = Avex::open_in_memory().unwrap();
        let day = GeneratedDay {
            key: "all".into(), name: "All".into(), word: "ALL".into(), accent_hex: "#fff".into(), archetype: "full".into(),
            exercises: library::POOL.iter().map(|d| GeneratedExercise { lib_id: d.id.into(), sets: 3, reps: d.default_reps.into() }).collect(),
        };
        a.save_program(&GenerationParams::new(3), &Preferences::default(), 1, &[day], 0).unwrap();
        a.set_setting("stack_plates", "10", 1).unwrap();
        let check = |a: &Avex| {
            let gear = a.gear().unwrap();
            let v = a.day_with_targets("all").unwrap().unwrap();
            assert_eq!(v.slots.len(), library::POOL.len());
            for c in &v.slots {
                assert_eq!(c.targets.len(), 3);
                for t in &c.targets { assert!(owned(&gear, c.unit, t), "{}: {t:?}", c.exercise_id); }
            }
            v
        };
        let fresh = check(&a);
        assert!(fresh.slots.iter().all(|c| c.last.is_none() && c.beat.iter().all(Option::is_none)));
        // Old history: every dumbbell lift at 15 lb and 12.5, every stack lift at 5.5 plates' pounds.
        a.conn.execute("INSERT INTO session (id, uid, day_key, started_at, finished_at, updated_at) VALUES (1, 'old', 'all', 1000, 2000, 2000)", []).unwrap();
        for (i, d) in library::POOL.iter().enumerate() {
            let le = i as i64 + 1;
            a.conn.execute("INSERT INTO logged_exercise (id, uid, session_id, exercise_id, name, unit, order_index, updated_at) VALUES (?1, ?2, 1, ?3, ?4, ?5, ?1, 2000)",
                params![le, format!("le{le}"), d.id, d.name, d.unit.code()]).unwrap();
            let (w, w2): (Option<f64>, Option<f64>) = match d.unit {
                ExerciseUnit::Dumbbell => (Some(15.0), Some(12.5)),
                ExerciseUnit::Plates => (Some(82.5), Some(300.0)),
                _ => (None, None),
            };
            for (k, (w, reps)) in [(w, 10), (w2, 8)].into_iter().enumerate() {
                a.conn.execute("INSERT INTO logged_set (uid, logged_exercise_id, set_index, weight_text, weight_lb, reps, completed_at, updated_at) VALUES (?1, ?2, ?3, 'x', ?4, ?5, 1500, 2000)",
                    params![format!("ls{le}-{k}"), le, k as i64, w, reps]).unwrap();
            }
        }
        let old = check(&a);
        let bench = old.slots.iter().find(|c| c.exercise_id == DB).unwrap();
        assert_eq!(bench.beat.iter().map(|b| b.as_ref().map(|s| (s.weight_lb, s.reps))).collect::<Vec<_>>(),
            [Some((Some(15.0), 10)), Some((Some(12.5), 8)), None], "the hint is last time's set as logged");
        // 15 lb is not a pair: the coach plans from 10 at the reps 15 × 10 predicts there (30), held
        // to the top of the widest band.
        assert_eq!(bench.targets.iter().map(|t| (t.load, t.reps)).collect::<Vec<_>>(), [(Some(Load::Lb(10.0)), Some(20)); 3]);
        assert_eq!(bench.target_range.as_deref(), Some("15-20"));
        assert_eq!(bench.target_cue.as_deref(), Some("try 10 lb"));
        let stack = old.slots.iter().find(|c| c.exercise_id == STACK).unwrap();
        assert_eq!(stack.targets[0].load, Some(Load::Plates(10.0)), "300 lb is past the stack: its top, on every set");
        assert_eq!(stack.targets[1].load, Some(Load::Plates(10.0)));
        // A gear change moves the targets with it.
        a.add_dumbbells(15.0, 3_000).unwrap();
        assert_eq!(check(&a).slots.iter().find(|c| c.exercise_id == DB).unwrap().targets[0].load, Some(Load::Lb(15.0)));
    }

    #[test]
    fn the_day_carries_the_library_facts_last_time_and_todays_work() {
        let mut a = Avex::open_in_memory().unwrap();
        assert!(a.day_with_targets("push").unwrap().is_none(), "no program");
        with_program(&mut a);
        assert!(a.day_with_targets("pull").unwrap().is_none(), "no such day");
        let s = a.start_workout("push", 1_000).unwrap();
        a.log_set(&set(s, DB, Load::Lb(20.0), 9, 1_100)).unwrap();
        a.finish_workout(s, 2_000).unwrap();
        let v = a.day_with_targets("push").unwrap().unwrap();
        assert_eq!((v.session, v.day.name.as_str()), (None, "Push"));
        let c = &v.slots[0];
        assert_eq!((c.name.as_str(), c.unit, c.muscle, c.sets, c.reps.as_str(), c.slot_key.as_deref()),
            ("DB Bench Press", ExerciseUnit::Dumbbell, Some(MuscleGroup::Chest), 3, "8-12", Some("push-0")));
        assert_eq!(c.library_note, library::by_id(DB).unwrap().note);
        assert_eq!(c.last.as_ref().map(|l| l.session), Some(s));
        assert_eq!(c.targets[0], SetTarget { load: Some(Load::Lb(20.0)), reps: Some(10), duration_seconds: None }, "9 in 8-12, unrated: one more");
        assert_eq!(c.targets[1], c.targets[0], "one set last time: every target builds on it");
        assert_eq!((c.target_cue.as_deref(), c.target_reason.as_str()), (Some("try 10 reps"), "keep this weight, and reach 12 reps on every set"));
        assert_eq!((c.beat[0].as_ref().map(|b| b.reps), c.beat[1].clone()), (Some(9), None));
        // In today's workout the card holds today's sets; last time stays the finished one.
        let today = a.start_workout("push", 3_000).unwrap();
        a.log_set(&set(today, DB, Load::Lb(10.0), 12, 3_100)).unwrap();
        let v = a.day_with_targets("push").unwrap().unwrap();
        assert_eq!(v.session, Some(today));
        assert_eq!(v.slots[0].logged.as_ref().unwrap().sets.len(), 1);
        assert_eq!(v.slots[0].last.as_ref().map(|l| l.session), Some(s));
        assert_eq!(a.day_with_targets("push").unwrap().unwrap().slots[1].targets[0].load, Some(Load::Plates(3.0)), "no history: a compound lift's starting guess");
    }

    /// The first workout back after a break eases the reps, never the pair (the layoff ramp read
    /// from the sessions, "now" the open workout's start); without an open workout nothing eases.
    #[test]
    fn the_first_workout_after_a_break_eases_the_reps() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let day = 24 * 60 * 60 * 1000;
        let s = a.start_workout("push", 1_000).unwrap();
        for k in 0..3 { a.log_set(&set(s, DB, Load::Lb(20.0), 10, 1_100 + k)).unwrap(); }
        a.finish_workout(s, 2_000).unwrap();
        let plain = a.day_with_targets("push").unwrap().unwrap();
        assert_eq!(plain.slots[0].targets[0].reps, Some(11));
        a.start_workout("push", 1_000 + 20 * day).unwrap();
        let back = a.day_with_targets("push").unwrap().unwrap();
        let c = &back.slots[0];
        assert_eq!((c.targets[0].load, c.targets[0].reps), (Some(Load::Lb(20.0)), Some(9)));
        assert_eq!(c.target_reason, "keep this weight, and reach 12 reps on every set · 2 reps easier: eased 10%, first session back after 20 days");
        assert_eq!(a.day_with_targets_at("push", None).unwrap().unwrap().slots[0].targets[0].reps, Some(11));
    }

    #[test]
    fn the_schedule_writes_the_setting_and_the_weekdays_together() {
        let mut a = Avex::open_in_memory().unwrap();
        assert_eq!(a.schedule().unwrap(), None);
        let days: Vec<GeneratedDay> = ["upper", "lower"].iter().map(|k| GeneratedDay {
            key: k.to_string(), name: k.to_string(), word: k.to_string(), accent_hex: "#fff".into(), archetype: k.to_string(), exercises: vec![],
        }).collect();
        a.save_program(&GenerationParams::new(2), &Preferences::default(), 1, &days, 0).unwrap();
        let week: [String; 7] = ["upper", "", "lower", "", "upper", "", ""].map(String::from);
        a.set_schedule(&week, 1_000).unwrap();
        assert_eq!(a.setting(SCHEDULE_KEY).unwrap().as_deref(), Some("upper,,lower,,upper,,"), "Kotlin's format");
        assert_eq!(a.schedule().unwrap(), Some(week.clone()));
        let wd = |a: &Avex| a.program().unwrap().unwrap().days.iter().map(|d| d.weekday).collect::<Vec<_>>();
        assert_eq!(wd(&a), [Some(1), Some(3)], "the first weekday naming the key");
        let cursor = a.cursor().unwrap();
        a.set_schedule(&week, 1_001).unwrap();
        assert_eq!(a.cursor().unwrap(), cursor + 1, "the setting only: unchanged days are not rewritten");
        a.set_schedule(&["", "lower", "", "", "", "", ""].map(String::from), 1_002).unwrap();
        assert_eq!(wd(&a), [None, Some(2)]);
        assert_eq!(parse_schedule("a,b"), ["a", "b", "", "", "", "", ""].map(String::from));
        assert_eq!(parse_schedule(""), <[String; 7]>::default());
    }

    #[test]
    fn the_gear_page_adds_pairs_and_sets_the_stack() {
        let mut a = Avex::open_in_memory().unwrap();
        assert_eq!(a.dumbbell_pairs().unwrap(), [DumbbellPair { weight_lb: 10.0, pairs: 1 }, DumbbellPair { weight_lb: 20.0, pairs: 1 }]);
        a.add_dumbbells(20.0, 1_000).unwrap();
        a.add_dumbbells(12.5, 1_001).unwrap();
        assert_eq!(a.dumbbell_pairs().unwrap().iter().map(|d| (d.weight_lb, d.pairs)).collect::<Vec<_>>(), [(10.0, 1), (12.5, 1), (20.0, 2)]);
        let uid: String = a.conn.query_row("SELECT uid FROM dumbbell WHERE weight_lb = 12.5", [], |r| r.get(0)).unwrap();
        assert_eq!(uid, "db:12.5");
        assert_eq!(a.gear().unwrap().dumbbells(), [10.0, 12.5, 20.0]);
        a.conn.execute("UPDATE dumbbell SET deleted = 1, updated_at = 2000 WHERE weight_lb = 10", []).unwrap();
        a.add_dumbbells(10.0, 2_001).unwrap();
        assert_eq!(a.dumbbell_pairs().unwrap()[0], DumbbellPair { weight_lb: 10.0, pairs: 1 }, "the removed row comes back");
        assert!(matches!(a.add_dumbbells(0.0, 3_000), Err(crate::avex::AvexError::Invalid(_))));
        a.set_stack_plates(Some(12), 3_000).unwrap();
        assert_eq!(a.gear().unwrap().stack_plates, Some(12));
        a.set_stack_plates(None, 3_001).unwrap();
        assert_eq!(a.gear().unwrap().stack_plates, None);
        assert!(a.set_stack_plates(Some(0), 3_002).is_err());
    }

    #[test]
    fn a_pair_is_removed_from_the_rack_and_added_back() {
        let mut a = Avex::open_in_memory().unwrap();
        a.add_dumbbells(20.0, 1_000).unwrap();
        a.remove_dumbbells(20.0, 2_000).unwrap();
        assert_eq!(a.gear().unwrap().dumbbells(), [10.0], "both 20 lb pairs are off the rack");
        let (deleted, at): (bool, i64) = a.conn.query_row("SELECT deleted, updated_at FROM dumbbell WHERE weight_lb = 20", [], |r| Ok((r.get(0)?, r.get(1)?))).unwrap();
        assert!(deleted && at == 2_000, "kept as a stamped row, so the change syncs");
        assert!(matches!(a.remove_dumbbells(20.0, 2_001), Err(crate::avex::AvexError::Invalid(_))), "not on the rack");
        assert!(matches!(a.remove_dumbbells(35.0, 2_002), Err(crate::avex::AvexError::Invalid(_))));
        a.add_dumbbells(20.0, 3_000).unwrap();
        assert_eq!(a.gear().unwrap().dumbbells(), [10.0, 20.0], "added back");
        // The last pair can go too: the rack is empty, not refused.
        a.remove_dumbbells(10.0, 4_000).unwrap();
        a.remove_dumbbells(20.0, 4_001).unwrap();
        assert!(a.gear().unwrap().dumbbells().is_empty());
    }

    /// Avex RS's home warm-up: plain movement for the day's muscles, then the first lift's ramp
    /// in the owner's units at loads he has; the Kotlin rule is left as it was.
    #[test]
    fn the_home_warm_up_is_plain_movement_then_the_first_lifts_ramp() {
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let v = a.day_with_targets("push").unwrap().unwrap();
        assert!(!a.has_own_warmup("push").unwrap());
        assert_eq!(v.warmup, rule_warmup(&v.slots), "the day still carries Kotlin's drills");
        let gear = Gear::default();
        let w = home_warmup(&v.slots, &gear);
        let words: Vec<(&str, &str)> = w.iter().map(|i| (i.label.as_str(), i.duration_hint.as_str())).collect();
        // A push day on 10 and 20 lb dumbbells, the bench's first target 20 lb.
        assert_eq!(v.slots[0].targets[0].load, Some(Load::Lb(20.0)));
        assert_eq!(words, [("March in place", "2 min easy"), ("Arm circles", "10 forward, 10 back"), ("Wall push-ups", "10 reps"),
            ("DB Bench Press, light", "10 lb × 8")]);
        assert!(w.iter().all(|i| i.uid.starts_with("home-")));
        assert_eq!(w.iter().map(|i| i.position).collect::<Vec<_>>(), [0, 1, 2, 3]);
        // The stack in plates: half for 8, three quarters for 4, never the working load.
        assert_eq!(home_ramp(ExerciseUnit::Plates, Some(4.0 * gear.plate_lb), &gear), [(2.0 * gear.plate_lb, 8), (3.0 * gear.plate_lb, 4)]);
        assert_eq!(home_ramp(ExerciseUnit::Plates, Some(2.0 * gear.plate_lb), &gear), [(gear.plate_lb, 8)]);
        assert!(home_ramp(ExerciseUnit::Plates, Some(gear.plate_lb), &gear).is_empty(), "nothing under one plate");
        assert!(home_ramp(ExerciseUnit::Dumbbell, Some(10.0), &gear).is_empty(), "nothing under the lightest pair");
        assert!(home_ramp(ExerciseUnit::Dumbbell, None, &gear).is_empty());
        // A stack day words the ramp in plates; a skipped lift is passed over.
        let mut slots = v.slots.clone();
        slots[0].skipped = true;
        slots[1].targets[0].load = Some(Load::Plates(4.0));
        let w = home_warmup(&slots, &gear);
        let ramp: Vec<&str> = w.iter().filter(|i| i.uid.starts_with("home-ramp")).map(|i| i.duration_hint.as_str()).collect();
        assert_eq!(ramp, ["2 plates × 8", "3 plates × 4"]);
        // A leg day gets leg movement.
        let mut legs = v.slots.clone();
        for s in &mut legs { s.muscle = Some(MuscleGroup::Quads); }
        let names: Vec<String> = home_warmup(&legs, &gear).into_iter().map(|i| i.label).take(3).collect();
        assert_eq!(names, ["March in place", "Bodyweight squats", "Leg swings"]);
    }

    /// Each of the open workout's sets carries the rest the store logged after it.
    #[test]
    fn todays_sets_carry_the_rest_logged_after_them() {
        use crate::avex::{NewRest, RestEnd};
        let mut a = Avex::open_in_memory().unwrap();
        with_program(&mut a);
        let s = a.start_workout("push", 1_000).unwrap();
        a.log_set(&set(s, DB, Load::Lb(20.0), 10, 10_000)).unwrap();
        a.log_rest(&NewRest { session: s, exercise_id: DB.into(), set_index: 0, planned_seconds: 90, realized_seconds: 60,
            ended_by: RestEnd::Skipped, seconds_added: 0, logged_at: 70_000 }).unwrap();
        a.log_set(&set(s, DB, Load::Lb(20.0), 10, 200_000)).unwrap();
        let v = a.day_with_targets("push").unwrap().unwrap();
        let sets = &v.slots[0].logged.as_ref().unwrap().sets;
        assert_eq!(sets.iter().map(|x| x.rested_seconds).collect::<Vec<_>>(), [Some(60), None]);
    }
}

//! The fixed plans (new, 2026-12-28; the owner: "make sure that the plans are good or if not
//! possible have premade plans"). One week for each number of training days, written by hand for his
//! gear (the MWM-989's stack, a flat bench, 10 and 20 lb dumbbells) and a first year of lifting.
//! Nothing is drawn: the same days give the same week, and the coach changes it from there.
//!
//! What each week holds to, checked by this file's tests through [`figures`]:
//!
//! - every big muscle twice a week from two days up, 8 to 13 direct sets on four days, the coach
//!   adding a set at a time where a lift stops gaining;
//! - as much rowing as pressing: horizontal pulls at least match horizontal presses, and all pulls
//!   together outnumber all presses;
//! - the lift that matters most first, on the stack where the stack has one, since it goes up a
//!   plate at a time and the dumbbells stop at 20 lb; one-joint lifts last;
//! - no lift twice in a day, and a muscle's two days use different lifts where the gear has two;
//! - at most six lifts a day from three days up, about 35 to 50 minutes.
//!
//! The evidence, and how Kotlin's drawn plans did on the same figures: apps/avex/docs/RS_HANDS_OFF.md.

use crate::generator::{self, GenerationParams, Preferences};
use crate::library::{self, ExerciseDef, MovementPattern as P, MuscleGroup as M};
use crate::program::{to_day_plans, DayArchetype, GeneratedDay, GeneratedExercise};
use crate::session;
use crate::splits;
use std::collections::BTreeSet;

/// The number of training days the app picks for him.
pub const DEFAULT_DAYS: i32 = 4;
/// The weekdays it picks (Monday first): never more than two lifting days in a row.
pub const DEFAULT_WEEK: [bool; 7] = [true, true, false, true, true, false, false];

/// The weekdays for `n` training days, spread out, Monday first.
pub fn weekdays(n: usize) -> [bool; 7] {
    let on: &[usize] = match n {
        0 => &[], 1 => &[0], 2 => &[0, 3], 3 => &[0, 2, 4], 4 => &[0, 1, 3, 4], 5 => &[0, 1, 2, 4, 5], 6 => &[0, 1, 2, 3, 4, 5], _ => &[0, 1, 2, 3, 4, 5, 6],
    };
    std::array::from_fn(|i| on.contains(&i))
}

/// (lift, sets, reps)
type Lift = (&'static str, u32, &'static str);

const PRESS: &str = "mwm-seated-bench-press";
const DB_PRESS: &str = "db-bench-press";
const LOW_ROW: &str = library::LOW_ROW;
const DB_ROW: &str = "db-row";
const WIDE: &str = "mwm-wide-lat-pulldown";
const CLOSE: &str = "mwm-close-grip-pulldown";
const OVERHEAD: &str = "db-overhead-press";
const LATERAL: &str = "db-lateral-raise";
const REAR: &str = "db-rear-delt-fly";
const FLY: &str = "db-fly";
const CURL: &str = "db-curl";
const HAMMER: &str = "db-hammer-curl";
const CABLE_CURL: &str = "mwm-standing-bicep-curl";
const PUSHDOWN: &str = "mwm-tricep-pushdown";
const OVER_TRI: &str = "db-overhead-tricep-ext";
const SQUAT: &str = "db-squat";
const LUNGE: &str = "db-reverse-lunge";
const LEG_EXT: &str = "leg-extension";
const LEG_CURL: &str = "leg-curl";
const HINGE: &str = "db-romanian-deadlift";
const BRIDGE: &str = "db-glute-bridge";
const CALF: &str = "standing-calf-raise";
const CALF_SIT: &str = "seated-calf-raise";
const CRUNCH: &str = "mwm-high-pulley-crunch";
const LEG_RAISE: &str = "lying-leg-raise";
const SIDE_BEND: &str = "mwm-oblique-side-bend";
const SUPERMAN: &str = "bw-superman";

/// The range of a lift on the stack, of one held in the hands, of a small one-joint lift, a side.
const STACK: &str = "8-12";
const HAND: &str = "10-15";
const SMALL: &str = "12-15";
const SIDE: &str = "8-12/leg";

/// The lifts of one day of the plan for `n` training days.
fn lifts(n: i32, key: &str) -> &'static [Lift] {
    match (n, key) {
        (1, _) => &[(SQUAT, 3, HAND), (PRESS, 3, STACK), (LOW_ROW, 3, STACK), (HINGE, 3, HAND), (WIDE, 3, STACK), (OVERHEAD, 2, STACK), (CABLE_CURL, 2, STACK), (CRUNCH, 2, HAND)],
        (2, "fb-a") => &[(SQUAT, 4, HAND), (PRESS, 4, STACK), (LOW_ROW, 4, STACK), (LEG_CURL, 3, HAND), (LATERAL, 3, SMALL), (PUSHDOWN, 2, HAND), (CRUNCH, 3, HAND)],
        (2, _) => &[(HINGE, 4, HAND), (DB_PRESS, 4, STACK), (CLOSE, 3, STACK), (DB_ROW, 4, HAND), (LEG_EXT, 3, HAND), (HAMMER, 2, STACK), (CALF, 3, SMALL)],
        (3, "fb-a") => &[(SQUAT, 3, HAND), (PRESS, 3, STACK), (LOW_ROW, 3, STACK), (LEG_CURL, 3, HAND), (LATERAL, 3, SMALL), (PUSHDOWN, 2, HAND)],
        (3, "fb-b") => &[(HINGE, 3, HAND), (DB_PRESS, 3, STACK), (CLOSE, 3, STACK), (LEG_EXT, 3, HAND), (HAMMER, 2, STACK), (CRUNCH, 3, HAND)],
        (3, _) => &[(LUNGE, 3, SIDE), (LOW_ROW, 3, STACK), (OVERHEAD, 3, STACK), (WIDE, 2, STACK), (REAR, 2, SMALL), (CALF, 3, SMALL)],
        (4, "upper-a") => &[(PRESS, 4, STACK), (LOW_ROW, 4, STACK), (OVERHEAD, 2, STACK), (WIDE, 3, STACK), (LATERAL, 2, SMALL), (PUSHDOWN, 2, HAND)],
        (4, "lower-a") => &[(SQUAT, 4, HAND), (LEG_CURL, 3, HAND), (LEG_EXT, 3, HAND), (CALF, 3, SMALL), (CABLE_CURL, 2, STACK), (CRUNCH, 3, HAND)],
        (4, "upper-b") => &[(CLOSE, 3, STACK), (DB_PRESS, 4, STACK), (DB_ROW, 4, HAND), (LATERAL, 3, SMALL), (REAR, 2, SMALL), (HAMMER, 2, STACK)],
        (4, _) => &[(HINGE, 4, HAND), (LUNGE, 3, SIDE), (LEG_CURL, 2, HAND), (CALF_SIT, 3, SMALL), (OVER_TRI, 2, STACK), (LEG_RAISE, 2, HAND)],
        (5, "push") => &[(PRESS, 4, STACK), (OVERHEAD, 3, STACK), (FLY, 2, SMALL), (LATERAL, 3, SMALL), (PUSHDOWN, 3, HAND)],
        (5, "pull") => &[(LOW_ROW, 4, STACK), (WIDE, 3, STACK), (REAR, 3, SMALL), (CABLE_CURL, 3, STACK), (SIDE_BEND, 2, SMALL)],
        (5, "legs") => &[(SQUAT, 4, HAND), (LEG_CURL, 3, HAND), (LEG_EXT, 3, HAND), (CALF, 3, SMALL), (CRUNCH, 3, HAND)],
        (5, "upper") => &[(CLOSE, 3, STACK), (DB_PRESS, 3, STACK), (DB_ROW, 3, HAND), (LATERAL, 2, SMALL), (HAMMER, 2, STACK), (OVER_TRI, 2, STACK)],
        (5, _) => &[(HINGE, 4, HAND), (LUNGE, 3, SIDE), (LEG_CURL, 2, HAND), (CALF_SIT, 3, SMALL), (LEG_RAISE, 2, HAND)],
        // Six days, and seven: seven adds a short easy day, not a seventh hard one.
        (_, "push-a") => &[(PRESS, 4, STACK), (OVERHEAD, 3, STACK), (LATERAL, 3, SMALL), (PUSHDOWN, 3, HAND)],
        (_, "pull-a") => &[(LOW_ROW, 4, STACK), (WIDE, 3, STACK), (REAR, 3, SMALL), (CABLE_CURL, 3, STACK)],
        (_, "legs-a") => &[(SQUAT, 4, HAND), (LEG_CURL, 3, HAND), (LEG_EXT, 2, HAND), (CALF, 3, SMALL), (CRUNCH, 3, HAND)],
        (_, "push-b") => &[(DB_PRESS, 4, STACK), (FLY, 2, SMALL), (LATERAL, 3, SMALL), (OVER_TRI, 3, STACK)],
        (_, "pull-b") => &[(CLOSE, 3, STACK), (DB_ROW, 4, HAND), (REAR, 2, SMALL), (HAMMER, 3, STACK)],
        (_, "legs-b") => &[(HINGE, 4, HAND), (LUNGE, 3, SIDE), (LEG_CURL, 2, HAND), (CALF_SIT, 3, SMALL), (LEG_RAISE, 2, HAND)],
        _ => &[(SIDE_BEND, 2, SMALL), (CALF, 2, SMALL), (CRUNCH, 2, HAND)],
    }
}

/// The lifts of one day of a week without the legs ([`splits::for_days`]'s days). The lower back
/// keeps the hinge on one day and the extension on the floor on another, the core two days.
fn lifts_no_legs(n: i32, key: &str) -> &'static [Lift] {
    match (n, key) {
        (1, _) => &[(PRESS, 4, STACK), (LOW_ROW, 4, STACK), (OVERHEAD, 3, STACK), (WIDE, 3, STACK), (CABLE_CURL, 2, STACK), (PUSHDOWN, 2, HAND), (HINGE, 2, HAND), (CRUNCH, 2, HAND)],
        (2, "upper-a") => &[(PRESS, 4, STACK), (LOW_ROW, 4, STACK), (WIDE, 3, STACK), (LATERAL, 3, SMALL), (PUSHDOWN, 3, HAND), (CRUNCH, 3, HAND)],
        (2, _) => &[(CLOSE, 3, STACK), (DB_PRESS, 4, STACK), (DB_ROW, 4, HAND), (OVERHEAD, 2, STACK), (HAMMER, 3, STACK), (HINGE, 2, HAND)],
        (_, "push" | "push-a") => &[(PRESS, 4, STACK), (OVERHEAD, 3, STACK), (LATERAL, 3, SMALL), (PUSHDOWN, 3, HAND), (CRUNCH, 3, HAND)],
        (_, "pull" | "pull-a") => &[(LOW_ROW, 4, STACK), (WIDE, 3, STACK), (REAR, 3, SMALL), (CABLE_CURL, 3, STACK), (HINGE, 2, HAND)],
        (_, "push-b") => &[(DB_PRESS, 4, STACK), (FLY, 2, SMALL), (LATERAL, 3, SMALL), (OVER_TRI, 3, STACK), (LEG_RAISE, 3, HAND)],
        (_, "pull-b") => &[(CLOSE, 3, STACK), (DB_ROW, 4, HAND), (REAR, 2, SMALL), (HAMMER, 3, STACK), (SUPERMAN, 2, HAND)],
        (_, "upper-a") => &[(LOW_ROW, 3, STACK), (PRESS, 2, STACK), (LATERAL, 2, SMALL), (REAR, 2, SMALL), (SIDE_BEND, 2, SMALL)],
        (_, "upper-b") => &[(DB_PRESS, 2, STACK), (LOW_ROW, 3, STACK), (LATERAL, 2, SMALL), (CURL, 2, STACK), (PUSHDOWN, 2, HAND)],
        _ => &[(DB_ROW, 3, HAND), (DB_PRESS, 3, STACK), (CLOSE, 3, STACK), (LATERAL, 2, SMALL), (HAMMER, 2, STACK), (OVER_TRI, 2, STACK)],
    }
}

/// Without the upper body: the four leg days as they stand in [`lifts`].
fn lifts_no_upper(key: &str) -> &'static [Lift] {
    match key {
        "lower-a" => &[(SQUAT, 4, HAND), (LEG_CURL, 3, HAND), (LEG_EXT, 3, HAND), (CALF, 3, SMALL), (CRUNCH, 3, HAND)],
        "lower-b" => &[(HINGE, 4, HAND), (LUNGE, 3, SIDE), (LEG_CURL, 2, HAND), (CALF_SIT, 3, SMALL), (LEG_RAISE, 2, HAND)],
        "legs" | "legs-a" => &[(SQUAT, 3, HAND), (LEG_CURL, 2, HAND), (LEG_EXT, 2, HAND), (BRIDGE, 2, SMALL), (CRUNCH, 2, HAND)],
        "legs-b" | "lower" => &[(HINGE, 3, HAND), (LUNGE, 2, SIDE), (BRIDGE, 2, SMALL), (CALF, 2, SMALL), (LEG_RAISE, 2, HAND)],
        _ => &[(CRUNCH, 3, HAND), (LEG_RAISE, 3, HAND), (SIDE_BEND, 2, SMALL)],
    }
}

/// The week for these inputs: the number of days, the parts left out, the lifts hidden, the areas
/// flagged, the session's length, a deload. The days (their keys, names and colours) are the ones
/// the app has always used, so each day keeps its history.
pub fn week(params: &GenerationParams, prefs: &Preferences) -> Vec<GeneratedDay> {
    let parts = params.body_parts();
    let whole = splits::BodyParts { skip: if parts.no_legs() || parts.no_upper() { parts.skip.clone() } else { BTreeSet::new() }, ..Default::default() };
    let days: Vec<DayArchetype> = splits::for_days(params.days_per_week, &whole);
    let n = params.days_per_week.clamp(1, 7);
    days.into_iter().map(|d| {
        let table = if parts.no_legs() && parts.no_upper() { lifts_no_upper("core") } else if parts.no_legs() { lifts_no_legs(n, &d.key) }
            else if parts.no_upper() { lifts_no_upper(&d.key) } else { lifts(n, &d.key) };
        let mut day = GeneratedDay { key: d.key.clone(), name: d.name, word: d.word, accent_hex: d.accent_hex, archetype: d.key, exercises: Vec::new() };
        for (id, sets, reps) in table {
            let Some(def) = library::by_id(id) else { continue };
            if params.leaves_out(def) { continue; }
            let taken: BTreeSet<String> = day.exercises.iter().map(|e| e.lib_id.clone()).chain(table.iter().filter(|l| l.0 != *id).map(|l| l.0.to_string())).collect();
            let Some(def) = stand_in(def, params, prefs, &taken) else { continue };
            let reps = if def.id == *id { reps } else { own_reps(def, reps) };
            day.exercises.push(GeneratedExercise { lib_id: def.id.into(), sets: *sets, reps: reps.into() });
        }
        if let Some(minutes) = params.session_minutes.filter(|m| *m > 0) { fit(&mut day, minutes as u32); }
        if params.deload { for e in &mut day.exercises { e.sets = deload_sets(e.sets); } }
        day
    }).collect()
}

/// A lighter week's sets: about half, never none.
pub fn deload_sets(sets: u32) -> u32 { ((sets as f64 * generator::DELOAD_FACTOR).round() as u32).max(1) }

/// `def`, or, when it is hidden or hits a flagged area, the best lift for the same muscle that is
/// not and the day does not hold. `None` when there is none.
fn stand_in(def: &'static ExerciseDef, params: &GenerationParams, prefs: &Preferences, taken: &BTreeSet<String>) -> Option<&'static ExerciseDef> {
    let fits = |d: &ExerciseDef| !prefs.disliked.contains(d.id) && !d.contraindications().iter().any(|a| params.problem_areas.contains(a));
    if fits(def) { return Some(def); }
    let pool: Vec<&'static ExerciseDef> = params.swap_pool(def).into_iter().filter(|d| fits(d) && d.difficulty != library::Difficulty::Advanced).collect();
    generator::rank_swap_candidates(def, &pool, taken).into_iter().next()
}

/// The range for a lift standing in: the slot's, except that a lift counted in its own way (to
/// failure, in seconds, a side) keeps its own.
pub fn own_reps(def: &'static ExerciseDef, slot: &'static str) -> &'static str {
    let plain = |r: &str| r.bytes().all(|b| b.is_ascii_digit() || b == b'-');
    if !plain(def.default_reps) { return def.default_reps; }
    if plain(slot) { slot } else { def.default_reps }
}

/// The day cut to `minutes`: a set at a time off the longest of the lifts after the first two, then
/// whole lifts from the end, never under three lifts.
fn fit(day: &mut GeneratedDay, minutes: u32) {
    let long = |d: &GeneratedDay| session::estimate_minutes(&to_day_plans(std::slice::from_ref(d))[0], session::default_rest_seconds) > minutes;
    while long(day) {
        let at = (2..day.exercises.len()).rev().max_by_key(|i| day.exercises[*i].sets).filter(|i| day.exercises[*i].sets > 2);
        match at {
            Some(i) => day.exercises[i].sets -= 1,
            None if day.exercises.len() > 3 => { day.exercises.pop(); }
            None => match day.exercises.iter_mut().max_by_key(|e| e.sets) { Some(e) if e.sets > 2 => e.sets -= 1, _ => break },
        }
    }
}

// ── What a week adds up to ───────────────────────────────────────────────────

/// One muscle's week.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct MuscleWeek {
    pub muscle: M,
    /// Sets of the lifts filed under it.
    pub direct: u32,
    /// Those, and half of each set that works it second (Pelland and others' way of counting).
    pub counted: f64,
    /// Days that train it directly.
    pub days: u32,
}

/// A week's figures.
#[derive(Debug, Clone, PartialEq)]
pub struct Figures {
    pub muscles: Vec<MuscleWeek>,
    pub horizontal_push: u32,
    pub vertical_push: u32,
    pub horizontal_pull: u32,
    pub vertical_pull: u32,
    /// Each day's minutes, sets and lifts.
    pub days: Vec<(u32, u32, usize)>,
    /// Days that do not open on a compound lift.
    pub weak_openers: usize,
    /// Compound lifts placed after a one-joint lift for the same muscle.
    pub out_of_order: usize,
}

impl Figures {
    pub fn of(&self, m: M) -> MuscleWeek { *self.muscles.iter().find(|x| x.muscle == m).expect("every muscle is listed") }
    pub fn push(&self) -> u32 { self.horizontal_push + self.vertical_push }
    pub fn pull(&self) -> u32 { self.horizontal_pull + self.vertical_pull }
}

/// The muscles a set of `d` also works, each counted half.
pub fn second(d: &ExerciseDef) -> &'static [M] {
    if d.id == "db-walking-lunge" { return &[M::Quads]; }
    match (d.pattern(), d.muscle) {
        (P::HorizontalPush, M::Triceps) => &[M::Chest],
        (P::HorizontalPush, _) => &[M::Triceps, M::Shoulders],
        (P::VerticalPush, M::Shoulders) if d.has_tag(library::ExerciseTag::Compound) => &[M::Triceps],
        (P::HorizontalPull, _) => &[M::Biceps, M::RearDelts],
        (P::VerticalPull, _) => &[M::Biceps],
        (P::Squat | P::Lunge, _) | (P::Hinge, _) => &[M::Glutes],
        _ => &[],
    }
}

pub fn figures(days: &[GeneratedDay]) -> Figures {
    let mut f = Figures {
        muscles: M::ALL.iter().map(|m| MuscleWeek { muscle: *m, direct: 0, counted: 0.0, days: 0 }).collect(),
        horizontal_push: 0, vertical_push: 0, horizontal_pull: 0, vertical_pull: 0, days: Vec::new(), weak_openers: 0, out_of_order: 0,
    };
    for (d, plan) in days.iter().zip(to_day_plans(days)) {
        let mut today: BTreeSet<M> = BTreeSet::new();
        let mut small: BTreeSet<M> = BTreeSet::new();
        for (i, e) in d.exercises.iter().enumerate() {
            let Some(def) = library::by_id(&e.lib_id) else { continue };
            let compound = def.has_tag(library::ExerciseTag::Compound);
            f.weak_openers += usize::from(i == 0 && !compound);
            if compound { f.out_of_order += usize::from(small.contains(&def.muscle)); } else { small.insert(def.muscle); }
            today.insert(def.muscle);
            for x in &mut f.muscles {
                if x.muscle == def.muscle { x.direct += e.sets; x.counted += e.sets as f64; }
                if second(def).contains(&x.muscle) { x.counted += e.sets as f64 / 2.0; }
            }
            match def.pattern() {
                P::HorizontalPush => f.horizontal_push += e.sets,
                P::VerticalPush if compound => f.vertical_push += e.sets,
                P::HorizontalPull => f.horizontal_pull += e.sets,
                P::VerticalPull => f.vertical_pull += e.sets,
                _ => {}
            }
        }
        for x in &mut f.muscles { x.days += u32::from(today.contains(&x.muscle)); }
        f.days.push((session::estimate_minutes(&plan, session::default_rest_seconds), d.exercises.iter().map(|e| e.sets).sum(), d.exercises.len()));
    }
    f
}

#[cfg(test)]
mod tests;

//! The warm-up (`domain/warmup/`: `WarmupEngine.kt`, `WarmupProtocol.kt`, `MobilityCatalog.kt`;
//! `ui/gym/train/DayWarmupBuilder.kt`, `DayWarmupHandlers.kt`; the hold menu's "Warm-up sets",
//! `components/TrainingHelpers.kt` `WarmupSuggesterDialog`).
//!
//! Two things come out of it. Before the first set, the day's prep drills: one pulse raiser and up to
//! two dynamic drills for the muscles the day trains ([`day_warmup`]). That screen has no ramp sets
//! (the Kotlin app took that section off on 2026-08-24; `WarmupFlow` keeps only the drills), so
//! [`day_warmup`] drops them. And from a lift's hold menu, its ramp sets ([`ramp_for`]).
//!
//! New in Avex RS (RS_SPEC.md 3.2): a ramp set only names a load the owner has. Where Kotlin rounds a
//! ramp load onto a 5 lb grid (or a whole plate), it goes through [`Gear::nearest`] here, and a step
//! that lands on the working load or repeats the one before it is dropped, as Kotlin drops it.
//!
//! Loads are stored pounds throughout, on a plate lift too (Kotlin's engine took a plate count
//! there); the percentage is of the working load either way.

use crate::gear::{Gear, LOAD_EPS_LB};
use crate::library::{ExerciseUnit, MuscleGroup};
use crate::program::ExercisePlan;
use crate::units::{format_plate_count, format_weight};
use serde::{Deserialize, Serialize};

/// Kotlin `WarmupPhase`, in the order they run.
#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "SCREAMING_SNAKE_CASE")]
pub enum WarmupPhase { Raise, Mobilize, Ramp }

/// A raise or mobilise drill. `seconds` only feeds the total.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize, schemars::JsonSchema)]
pub struct WarmupDrill {
    pub id: String,
    pub phase: WarmupPhase,
    pub name: String,
    pub prescription: String,
    pub why: String,
    pub seconds: u32,
}

/// One ramp set. `load_lb` is `None` for the unloaded rehearsal set.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize, schemars::JsonSchema)]
pub struct RampSet {
    pub id: String,
    pub exercise_name: String,
    pub unit: ExerciseUnit,
    pub load_lb: Option<f64>,
    pub reps: u32,
    /// Of the working load, not of a max.
    pub percent_of_working: u32,
    pub rest_seconds: u32,
    pub seconds: u32,
}

#[derive(Debug, Clone, PartialEq, Serialize, Deserialize, schemars::JsonSchema)]
pub enum WarmupStep { Drill(WarmupDrill), Ramp(RampSet) }

impl WarmupStep {
    pub fn id(&self) -> &str { match self { Self::Drill(d) => &d.id, Self::Ramp(r) => &r.id } }
    pub fn phase(&self) -> WarmupPhase { match self { Self::Drill(d) => d.phase, Self::Ramp(_) => WarmupPhase::Ramp } }
    pub fn seconds(&self) -> u32 { match self { Self::Drill(d) => d.seconds, Self::Ramp(r) => r.seconds } }
}

/// Kotlin `WarmupProtocol`: the steps in the order they are done.
#[derive(Debug, Clone, Default, PartialEq, Serialize, Deserialize, schemars::JsonSchema)]
pub struct WarmupProtocol { pub steps: Vec<WarmupStep> }

impl WarmupProtocol {
    pub fn is_empty(&self) -> bool { self.steps.is_empty() }
    pub fn total_seconds(&self) -> u32 { self.steps.iter().map(WarmupStep::seconds).sum() }
    /// Rounded minutes, at least 1 when there is anything to do.
    pub fn total_minutes(&self) -> u32 { if self.is_empty() { 0 } else { ((self.total_seconds() + 30) / 60).max(1) } }
    /// The drills alone, what `WarmupFlow` lists (`steps.filterIsInstance<WarmupDrill>()`).
    pub fn drills(&self) -> impl Iterator<Item = &WarmupDrill> {
        self.steps.iter().filter_map(|s| match s { WarmupStep::Drill(d) => Some(d), _ => None })
    }
    pub fn ramp(&self) -> impl Iterator<Item = &RampSet> {
        self.steps.iter().filter_map(|s| match s { WarmupStep::Ramp(r) => Some(r), _ => None })
    }
}

/// Kotlin `WarmupExercise`, without `loadStep` and `barLoad` (the owner's gear decides loads, and
/// there is no barbell). `working_lb` is `None` for bodyweight or a lift with no load known.
#[derive(Debug, Clone, PartialEq)]
pub struct WarmupLift {
    pub id: String,
    pub name: String,
    pub muscle: MuscleGroup,
    pub unit: ExerciseUnit,
    pub is_compound: bool,
    pub working_lb: Option<f64>,
    pub target_reps: i32,
}

impl WarmupLift {
    /// Kotlin `toWarmupExercise`: compound by [`crate::session::is_compound`], the target reps the
    /// low end of the plan's range ([`min_reps_of`]).
    pub fn from_plan(plan: &ExercisePlan, working_lb: Option<f64>) -> Self {
        WarmupLift {
            id: plan.id.clone(), name: plan.name.clone(), muscle: plan.muscle, unit: plan.unit,
            is_compound: crate::session::is_compound(plan), working_lb, target_reps: min_reps_of(&plan.reps),
        }
    }
}

// ── Intensity and ramp shape ─────────────────────────────────────────────────

/// Kotlin `intensityOf`: the inverse of Epley, 1.0 at a single or less.
pub fn intensity_of(reps: i32) -> f64 { if reps <= 1 { 1.0 } else { 1.0 / (1.0 + reps as f64 / 30.0) } }

/// Fractions of the working load by rung count.
const RAMP_FRACTIONS: [&[f64]; 5] = [
    &[0.55], &[0.50, 0.75], &[0.45, 0.65, 0.85], &[0.40, 0.60, 0.75, 0.90], &[0.40, 0.55, 0.70, 0.83, 0.93],
];
/// Time a ramp set takes before its rest.
pub const RAMP_WORK_SECONDS: u32 = 25;
/// Allowance for a line the owner wrote.
pub const CUSTOM_DRILL_SECONDS: u32 = 45;

/// Kotlin `rampSetCount`.
pub fn ramp_set_count(intensity: f64, is_compound: bool, already_warm: bool) -> usize {
    if already_warm { return usize::from(is_compound && intensity >= 0.80); }
    if !is_compound { return if intensity >= 0.80 { 2 } else { 1 }; }
    match intensity {
        i if i < 0.62 => 1,
        i if i < 0.70 => 2,
        i if i < 0.80 => 3,
        i if i < 0.90 => 4,
        _ => 5,
    }
}

/// Kotlin `rampReps`, from absolute intensity.
pub fn ramp_reps(fraction: f64, working_intensity: f64) -> u32 {
    match fraction * working_intensity {
        a if a < 0.45 => 8,
        a if a < 0.55 => 5,
        a if a < 0.65 => 4,
        a if a < 0.73 => 3,
        a if a < 0.82 => 2,
        _ => 1,
    }
}

/// Kotlin `rampRest`.
pub fn ramp_rest(fraction: f64, working_intensity: f64) -> u32 {
    match fraction * working_intensity { a if a < 0.60 => 30, a if a < 0.75 => 45, _ => 75 }
}

/// Kotlin `rampFor`, with every load from `gear`. Each fraction of the working load goes to the
/// nearest owned load; a step at or above the working load, or not above the step before, is
/// dropped. A lift with no load known, bodyweight, or a unit the owner has no loads for (`Weight`)
/// gets one unloaded rehearsal set when it is a cold compound, else nothing.
pub fn ramp_for(lift: &WarmupLift, gear: &Gear, already_warm: bool) -> Vec<RampSet> {
    let intensity = intensity_of(lift.target_reps);
    let count = ramp_set_count(intensity, lift.is_compound, already_warm);
    if count == 0 { return Vec::new(); }
    let working = lift.working_lb.filter(|w| w.is_finite() && *w > 0.0 && lift.unit != ExerciseUnit::Bodyweight);
    let Some(working) = working.filter(|w| gear.nearest(lift.unit, *w).is_some()) else {
        if !lift.is_compound || already_warm { return Vec::new(); }
        return vec![RampSet {
            id: format!("ramp-{}-feel", lift.id), exercise_name: lift.name.clone(), unit: lift.unit, load_lb: None,
            reps: (lift.target_reps / 2).clamp(3, 8) as u32, percent_of_working: 0, rest_seconds: 30,
            seconds: RAMP_WORK_SECONDS + 30,
        }];
    };
    let mut out = Vec::new();
    let mut last = 0.0;
    for (index, fraction) in RAMP_FRACTIONS[count - 1].iter().enumerate() {
        let Some(load) = gear.nearest(lift.unit, working * fraction) else { continue };
        if load >= working - LOAD_EPS_LB || load <= last + LOAD_EPS_LB { continue; }
        last = load;
        // Measured against the load prescribed, not the ideal fraction.
        let effective = load / working;
        let rest = ramp_rest(effective, intensity);
        out.push(RampSet {
            id: format!("ramp-{}-{index}", lift.id), exercise_name: lift.name.clone(), unit: lift.unit,
            load_lb: Some(load), reps: ramp_reps(effective, intensity),
            percent_of_working: (effective * 100.0 + 0.5).floor() as u32, rest_seconds: rest,
            seconds: RAMP_WORK_SECONDS + rest,
        });
    }
    out
}

// ── The protocol ─────────────────────────────────────────────────────────────

fn drill(id: &str, phase: WarmupPhase, name: &str, prescription: &str, why: &str, seconds: u32) -> WarmupDrill {
    WarmupDrill { id: id.into(), phase, name: name.into(), prescription: prescription.into(), why: why.into(), seconds }
}

/// `MobilityCatalog.byMuscle`: (id, name, dose, why, seconds), best first. Biceps, triceps, rear
/// delts and calves have none on purpose.
fn catalog(muscle: MuscleGroup) -> &'static [(&'static str, &'static str, &'static str, &'static str, u32)] {
    use MuscleGroup::*;
    match muscle {
        Chest => &[
            ("scap-pushup", "Scapular push-ups", "10 reps", "Wakes the serratus that stabilises every press", 40),
            ("arm-swing-cross", "Cross-body arm swings", "10 each side", "Takes the shoulder through its pressing range", 30),
        ],
        Back => &[
            ("cat-cow", "Cat cow", "8 slow reps", "Frees the mid-back that rows pull from", 40),
            ("scap-hang", "Scapular hangs", "8 reps", "Trains the shoulder blade to move before you load it", 40),
        ],
        Shoulders => &[
            ("arm-circles", "Arm circles", "10 forward, 10 back", "Warms the joint through its full circle", 30),
            ("dislocates", "Towel dislocates", "10 reps", "Opens overhead range with a wide grip", 40),
        ],
        Quads => &[
            ("bw-squat", "Bodyweight squats", "10 slow reps", "Rehearses the exact pattern you are about to load", 45),
            ("leg-swing-lateral", "Lateral leg swings", "10 each leg", "Loosens the hip for a deeper squat", 40),
        ],
        Hamstrings => &[
            ("leg-swing-front", "Leg swings, front to back", "10 each leg", "Lengthens the hamstring without holding a stretch", 40),
            ("hinge-drill", "Unloaded hip hinge", "10 reps", "Grooves the hinge before you add weight", 40),
        ],
        Glutes => &[
            ("glute-bridge", "Glute bridges", "12 reps", "Switches the glutes on so the low back does less", 45),
            ("hip-circles", "Standing hip circles", "8 each side", "Frees the hip in the plane lunges use", 40),
        ],
        Core => &[("dead-bug", "Dead bugs", "8 each side", "Braces the trunk that every heavy set relies on", 45)],
        RearDelts | Biceps | Triceps | Calves => &[],
    }
}

/// The mobilise drills cap (`MobilityCatalog.forMuscles` default `limit`).
pub const MOBILITY_LIMIT: usize = 2;

/// Kotlin `MobilityCatalog.forMuscles`: round-robin by rank, distinct ids, up to `limit`.
pub fn mobility_for(muscles: &[MuscleGroup], limit: usize) -> Vec<WarmupDrill> {
    let mut picked: Vec<WarmupDrill> = Vec::new();
    let mut depth = 0;
    while picked.len() < limit && depth < 2 {
        let mut added = false;
        for m in muscles {
            if picked.len() >= limit { break; }
            let Some(&(id, name, dose, why, s)) = catalog(*m).get(depth) else { continue };
            if !picked.iter().any(|d| d.id == id) {
                picked.push(drill(id, WarmupPhase::Mobilize, name, dose, why, s));
                added = true;
            }
        }
        if !added { break; }
        depth += 1;
    }
    picked
}

fn is_lower(m: MuscleGroup) -> bool {
    matches!(m, MuscleGroup::Quads | MuscleGroup::Hamstrings | MuscleGroup::Glutes | MuscleGroup::Calves)
}

/// Kotlin `raiseFor`: the longer dose when half or more of the lifts are lower body.
fn raise_for(lifts: &[WarmupLift]) -> WarmupDrill {
    if lifts.iter().filter(|l| is_lower(l.muscle)).count() * 2 >= lifts.len() {
        drill("raise-lower", WarmupPhase::Raise, "Bike, brisk walk, or jumping jacks", "90s easy", "Warm muscle produces more force", 90)
    } else {
        drill("raise-upper", WarmupPhase::Raise, "Jumping jacks or arm swings", "60s easy", "Raises muscle temperature before anything loads", 60)
    }
}

/// Muscles by how many lifts train them, most first; ties keep first appearance (Kotlin's
/// `groupingBy().eachCount()` then a stable `sortedByDescending`).
fn ranked_muscles(lifts: &[WarmupLift]) -> Vec<MuscleGroup> {
    let mut counts: Vec<(MuscleGroup, usize)> = Vec::new();
    for l in lifts {
        match counts.iter_mut().find(|(m, _)| *m == l.muscle) { Some(c) => c.1 += 1, None => counts.push((l.muscle, 1)) }
    }
    counts.sort_by_key(|c| std::cmp::Reverse(c.1));
    counts.into_iter().map(|(m, _)| m).collect()
}

/// Kotlin `WarmupEngine.build`: the raise drill, the mobilise drills (or the owner's own lines in
/// their place), then the ramp for the first lift only.
pub fn build(lifts: &[WarmupLift], custom_drills: Option<&[String]>, gear: &Gear) -> WarmupProtocol {
    build_with(lifts, custom_drills, Some(gear))
}

/// What the day's warm-up screen shows: [`build`] without the ramp (removed from that screen on
/// 2026-08-24). Pass the lifts in order, skipped ones left out (`rebuildWarmupProtocol`).
pub fn day_warmup(lifts: &[WarmupLift], custom_drills: Option<&[String]>) -> WarmupProtocol {
    build_with(lifts, custom_drills, None)
}

fn build_with(lifts: &[WarmupLift], custom: Option<&[String]>, ramp: Option<&Gear>) -> WarmupProtocol {
    let mut steps = Vec::new();
    match custom {
        Some(lines) => {
            if lines.is_empty() && lifts.is_empty() { return WarmupProtocol::default(); }
            for (i, line) in lines.iter().enumerate() {
                steps.push(WarmupStep::Drill(drill(&format!("custom-{i}"), WarmupPhase::Mobilize, line, "", "", CUSTOM_DRILL_SECONDS)));
            }
        }
        None => {
            if lifts.is_empty() { return WarmupProtocol::default(); }
            steps.push(WarmupStep::Drill(raise_for(lifts)));
            steps.extend(mobility_for(&ranked_muscles(lifts), MOBILITY_LIMIT).into_iter().map(WarmupStep::Drill));
        }
    }
    if let (Some(gear), Some(first)) = (ramp, lifts.first()) {
        steps.extend(ramp_for(first, gear, false).into_iter().map(WarmupStep::Ramp));
    }
    WarmupProtocol { steps }
}

// ── The day around it ────────────────────────────────────────────────────────

/// `DayWarmupBuilder.minRepsOf`: the smallest number in the reps text ("8-10" is 8, "10/leg" 10,
/// "30-60s" 30), 10 when there is none.
pub fn min_reps_of(reps: &str) -> i32 {
    reps.split(|c: char| !c.is_ascii_digit()).filter(|s| !s.is_empty()).filter_map(|s| s.parse::<i32>().ok()).min().unwrap_or(10)
}

/// The day's working load (`DayWarmupBuilder.workingLoad`): today's target, else last time's
/// heaviest set, else the all-time best.
pub fn day_working_lb(suggested: Option<f64>, prior_max: Option<f64>, all_time_best: Option<f64>) -> Option<f64> {
    suggested.or(prior_max).or(all_time_best)
}

/// The hold menu's working load (`DayScreen`, `warmupSuggesterForExerciseId`): today's target, else
/// the last set logged today, else last time's heaviest. Not the same order as [`day_working_lb`],
/// as in Kotlin.
pub fn suggester_working_lb(suggested: Option<f64>, last_logged_today: Option<f64>, prior_max: Option<f64>) -> Option<f64> {
    suggested.or(last_logged_today).or(prior_max)
}

/// "Already warm": a lift before this one in the day, on the same muscle, has sets logged.
/// `earlier` is (muscle, has logged sets) for each lift before it.
pub fn already_warm(muscle: MuscleGroup, earlier: impl IntoIterator<Item = (MuscleGroup, bool)>) -> bool {
    earlier.into_iter().any(|(m, logged)| m == muscle && logged)
}

/// The hold menu's line when a working load is typed and no ramp comes back.
pub fn suggester_empty_line(already_warm: bool) -> &'static str {
    if already_warm { "Already warm from earlier work. Go straight to your working set." }
    else { "Light enough to start on your working set." }
}

/// The hold menu's field seed (`warmupSeedText`, pounds only): a plate count on a plate lift, the
/// pounds otherwise, and the pounds when the plate weight is unusable.
pub fn suggester_seed_text(working_lb: f64, unit: ExerciseUnit, plate_lb: f64) -> String {
    if unit == ExerciseUnit::Plates {
        format_plate_count(if plate_lb > 0.0 { working_lb / plate_lb } else { working_lb })
    } else {
        crate::units::weight_input_value(working_lb)
    }
}

/// A ramp row as the hold menu prints it: ("SET 1", "10 lb × 8", "50% · 30S").
pub fn ramp_row(index: usize, set: &RampSet, plate_lb: f64) -> (String, String, String) {
    let load = match set.load_lb {
        None => format!("Bodyweight × {}", set.reps),
        Some(lb) if set.unit == ExerciseUnit::Plates => {
            // Kotlin `load.toInt()` on the plate count.
            let plates = if plate_lb > 0.0 { (lb / plate_lb + 1e-9) as i64 } else { lb as i64 };
            format!("{} × {}", if plates == 1 { "1 plate".to_string() } else { format!("{plates} plates") }, set.reps)
        }
        Some(lb) => format!("{} × {}", format_weight(lb), set.reps),
    };
    (format!("SET {}", index + 1), load, format!("{}% · {}S", set.percent_of_working, set.rest_seconds))
}

/// "Not today" / "Not this week" (`DayWarmupHandlers`).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum WarmupOff { Today, ThisWeek }

/// The local date the warm-up comes back on: tomorrow, or the next Monday (a week on, when today is
/// Monday: `TemporalAdjusters.next`). The caller turns it into that day's local midnight, stores it,
/// and skips the warm-up while now is before it ([`warmup_auto_skipped`]).
pub fn warmup_off_until(today: jiff::civil::Date, off: WarmupOff) -> jiff::civil::Date {
    match off {
        WarmupOff::Today => today.tomorrow().unwrap_or(today),
        WarmupOff::ThisWeek => today.nth_weekday(1, jiff::civil::Weekday::Monday).unwrap_or(today),
    }
}

/// `beginSessionForThisDay`: the warm-up is skipped while now is before the stored instant.
pub fn warmup_auto_skipped(now_ms: i64, disabled_until_ms: i64) -> bool { now_ms < disabled_until_ms }

// Ported from domain/warmup/WarmupEngineTest.kt (names kept), plus
// ui/gym/train/components/WarmupSeedTextTest.kt at the end. Kotlin's lifts were 225 to 315 lb on a
// barbell (`WEIGHT`); with no barbell owned, the shape tests run on a plate stack of 5 lb plates,
// which reaches every load Kotlin's 2.5 lb grid rounded to closely enough for the same properties.
#[cfg(test)]
mod tests {
    use super::*;
    use crate::library::{by_id, ExerciseUnit::*, MuscleGroup::*};

    fn lift(unit: ExerciseUnit, working: Option<f64>, reps: i32) -> WarmupLift {
        WarmupLift { id: "e1".into(), name: "Goblet Squat".into(), muscle: Quads, unit, is_compound: true, working_lb: working, target_reps: reps }
    }
    fn on(id: &str, name: &str, muscle: MuscleGroup, reps: i32) -> WarmupLift {
        WarmupLift { id: id.into(), name: name.into(), muscle, ..lift(Plates, Some(200.0), reps) }
    }
    /// A stack fine enough to stand in for Kotlin's barbell grid.
    fn fine() -> Gear { Gear { dumbbells_lb: vec![], plate_lb: 5.0, stack_plates: None } }
    fn loads(r: &[RampSet]) -> Vec<f64> { r.iter().map(|s| s.load_lb.unwrap()).collect() }

    #[test]
    fn intensity_is_the_inverse_of_the_apps_own_epley_convention() {
        for reps in [1, 3, 5, 8, 10, 15, 20] {
            assert!((100.0 / crate::e1rm::epley(100.0, reps) - intensity_of(reps)).abs() < 1e-9, "reps={reps}");
        }
    }

    #[test]
    fn intensity_lands_on_the_standard_load_rep_anchors() {
        assert!((intensity_of(5) - 0.857).abs() < 0.005);
        assert!((intensity_of(10) - 0.750).abs() < 0.005);
        assert!((intensity_of(15) - 0.667).abs() < 0.005);
    }

    #[test]
    fn intensity_never_divides_by_zero_on_a_nonsense_rep_target() {
        assert_eq!(intensity_of(0), intensity_of(1));
        assert_eq!(intensity_of(-5), intensity_of(1));
    }

    #[test]
    fn ramp_depth_rises_with_working_intensity() {
        let counts: Vec<usize> = [20, 15, 10, 5, 2].iter().map(|&r| ramp_set_count(intensity_of(r), true, false)).collect();
        assert_eq!(counts, vec![1, 2, 3, 4, 5]);
    }

    #[test]
    fn a_warm_muscle_collapses_the_ramp() {
        assert_eq!(ramp_set_count(intensity_of(3), true, true), 1);
        assert_eq!(ramp_set_count(intensity_of(10), true, true), 0);
        assert_eq!(ramp_set_count(intensity_of(3), false, true), 0);
    }

    #[test]
    fn isolation_work_never_gets_a_compounds_full_ladder() {
        for reps in [3, 8, 12, 20] {
            let i = intensity_of(reps);
            let iso = ramp_set_count(i, false, false);
            assert!(iso <= 2 && iso <= ramp_set_count(i, true, false), "reps={reps}");
        }
    }

    #[test]
    fn ramp_climbs_stays_under_the_working_load_and_never_repeats_a_rung() {
        let ramp = ramp_for(&lift(Plates, Some(225.0), 5), &fine(), false);
        assert!(ramp.len() >= 4, "expected a real ladder");
        let l = loads(&ramp);
        let mut sorted = l.clone();
        sorted.sort_by(f64::total_cmp);
        sorted.dedup();
        assert_eq!(sorted, l);
        assert!(l.iter().all(|x| *x < 225.0));
    }

    #[test]
    fn ramp_reps_fall_as_the_load_rises_so_no_warmup_set_is_hard() {
        let reps: Vec<u32> = ramp_for(&lift(Plates, Some(225.0), 3), &fine(), false).iter().map(|s| s.reps).collect();
        assert!(reps.windows(2).all(|w| w[0] >= w[1]));
        assert!(*reps.last().unwrap() <= 2, "top rung should be a single or a double");
    }

    #[test]
    fn ramp_reps_follow_absolute_intensity_not_share_of_the_working_load() {
        assert!(ramp_reps(0.90, intensity_of(3)) < ramp_reps(0.90, intensity_of(15)));
    }

    /// Kotlin: 70 lb dumbbells for 8. The owner's pairs: 20 lb for 8 gives the 10s for 8.
    #[test]
    fn a_light_high_rep_lift_is_never_given_a_near_maximal_warmup_double() {
        let ramp = ramp_for(&lift(Dumbbell, Some(20.0), 8), &Gear::default(), false);
        assert!(!ramp.is_empty());
        assert!(ramp.last().unwrap().reps >= 3, "top rung was {} reps", ramp.last().unwrap().reps);
    }

    #[test]
    fn a_heavy_ramp_tapers_strictly_never_repeating_a_rep_count() {
        let reps: Vec<u32> = ramp_for(&lift(Plates, Some(315.0), 3), &fine(), false).iter().map(|s| s.reps).collect();
        assert!(reps.windows(2).all(|w| w[0] > w[1]), "got {reps:?}");
    }

    #[test]
    fn the_last_jump_into_the_working_set_is_the_smallest_one() {
        let mut l = loads(&ramp_for(&lift(Plates, Some(300.0), 3), &fine(), false));
        l.push(300.0);
        let gaps: Vec<f64> = l.windows(2).map(|w| w[1] - w[0]).collect();
        let min = gaps.iter().copied().fold(f64::INFINITY, f64::min);
        assert_eq!(*gaps.last().unwrap(), min, "final gap should be the tightest: {gaps:?}");
    }

    #[test]
    fn rest_lengthens_toward_the_top_of_the_ramp() {
        let rests: Vec<u32> = ramp_for(&lift(Plates, Some(300.0), 3), &fine(), false).iter().map(|s| s.rest_seconds).collect();
        assert!(rests.windows(2).all(|w| w[0] <= w[1]));
    }

    /// Kotlin: "dumbbell loads land on the 5 lb grid". Here: on the owned pairs.
    #[test]
    fn dumbbell_loads_land_on_owned_pairs() {
        let g = Gear::default();
        let ramp = ramp_for(&lift(Dumbbell, Some(20.0), 8), &g, false);
        assert!(!ramp.is_empty());
        for s in &ramp { assert!(g.is_available(Dumbbell, s.load_lb.unwrap())); }
    }

    #[test]
    fn plate_machines_are_prescribed_in_whole_plates() {
        let ramp = ramp_for(&lift(Plates, Some(8.0 * 15.0), 10), &Gear::default(), false);
        assert!(!ramp.is_empty());
        for s in &ramp { assert_eq!(s.load_lb.unwrap() % 15.0, 0.0); }
    }

    /// Kotlin: 20 lb on the 5 lb grid gave loads in 5..15. Here the 10s, once.
    #[test]
    fn a_light_lift_on_a_coarse_grid_never_repeats_the_same_loadable_weight() {
        let ramp = ramp_for(&lift(Dumbbell, Some(20.0), 5), &Gear::default(), false);
        assert_eq!(loads(&ramp), vec![10.0]);
    }

    #[test]
    fn percent_is_reported_against_the_rounded_load_actually_prescribed() {
        for s in ramp_for(&lift(Plates, Some(120.0), 8), &Gear::default(), false) {
            assert_eq!(s.percent_of_working, (s.load_lb.unwrap() / 120.0 * 100.0).round() as u32);
        }
    }

    #[test]
    fn an_unknown_working_load_gives_a_rehearsal_set_never_an_invented_number() {
        let ramp = ramp_for(&lift(Plates, None, 8), &Gear::default(), false);
        assert_eq!(ramp.len(), 1);
        assert_eq!(ramp[0].load_lb, None);
        assert_eq!(ramp[0].percent_of_working, 0);
    }

    #[test]
    fn bodyweight_compounds_rehearse_and_bodyweight_isolation_does_not() {
        assert_eq!(ramp_for(&lift(Bodyweight, None, 8), &Gear::default(), false).len(), 1);
        let iso = WarmupLift { is_compound: false, ..lift(Bodyweight, None, 8) };
        assert!(ramp_for(&iso, &Gear::default(), false).is_empty());
    }

    #[test]
    fn a_warm_muscle_with_no_known_load_gets_nothing_at_all() {
        assert!(ramp_for(&lift(Plates, None, 8), &Gear::default(), true).is_empty());
    }

    #[test]
    fn the_protocol_runs_raise_then_mobilize_then_ramp() {
        let lifts = [on("a", "Squat", Quads, 5), WarmupLift { is_compound: false, ..on("b", "Leg Curl", Hamstrings, 8) }];
        let p = build(&lifts, None, &Gear::default());
        let phases: Vec<WarmupPhase> = p.steps.iter().map(WarmupStep::phase).collect();
        assert_eq!(phases[0], WarmupPhase::Raise);
        assert!(phases.windows(2).all(|w| w[0] <= w[1]));
        assert!(phases.contains(&WarmupPhase::Mobilize) && phases.contains(&WarmupPhase::Ramp));
    }

    #[test]
    fn only_the_first_exercise_is_ramped_because_the_effect_decays() {
        let lifts = [on("a", "Squat", Quads, 5), on("b", "Romanian Deadlift", Hamstrings, 5), on("c", "Leg Curl", Hamstrings, 12)];
        let p = build(&lifts, None, &Gear::default());
        assert!(p.ramp().count() > 0 && p.ramp().all(|r| r.exercise_name == "Squat"));
    }

    #[test]
    fn mobilize_drills_only_cover_muscles_the_session_actually_trains() {
        let p = build(&[on("a", "Bench", Chest, 8)], None, &Gear::default());
        let drills: Vec<&WarmupDrill> = p.drills().filter(|d| d.phase == WarmupPhase::Mobilize).collect();
        assert!(!drills.is_empty());
        assert!(drills.iter().all(|d| !d.id.contains("squat") && !d.id.contains("leg-swing")));
    }

    #[test]
    fn mobilize_work_is_capped_so_the_warmup_cannot_become_a_second_workout() {
        let all: Vec<WarmupLift> = MuscleGroup::ALL.iter().enumerate().map(|(i, m)| on(&format!("e{i}"), "X", *m, 10)).collect();
        assert!(build(&all, None, &Gear::default()).steps.iter().filter(|s| s.phase() == WarmupPhase::Mobilize).count() <= 2);
    }

    #[test]
    fn a_lower_body_session_gets_the_longer_pulse_raiser() {
        let raise = |m| day_warmup(&[on("a", "X", m, 8)], None).steps[0].seconds();
        assert!(raise(Quads) > raise(Chest));
    }

    #[test]
    fn custom_drills_replace_the_generated_ones_but_keep_the_ramp() {
        let lines = vec!["Treadmill 5 min".to_string(), "Hip openers".to_string()];
        let p = build(&[on("a", "Squat", Quads, 5)], Some(&lines), &Gear::default());
        assert_eq!(p.drills().map(|d| d.name.as_str()).collect::<Vec<_>>(), vec!["Treadmill 5 min", "Hip openers"]);
        assert!(p.ramp().count() > 0);
    }

    #[test]
    fn no_exercises_means_no_warmup_to_gate_on() {
        assert!(build(&[], None, &Gear::default()).is_empty());
        assert!(build(&[], Some(&[]), &Gear::default()).is_empty());
    }

    #[test]
    fn the_whole_warmup_stays_short_enough_to_actually_do() {
        let p = build(&[on("a", "Squat", Quads, 5), on("b", "RDL", Hamstrings, 8)], None, &fine());
        assert!((3..=8).contains(&p.total_minutes()), "got {}", p.total_minutes());
        assert!(p.steps.len() <= 8);
    }

    #[test]
    fn every_rendered_string_obeys_the_copy_rules() {
        let all: Vec<WarmupLift> = MuscleGroup::ALL.iter().enumerate().map(|(i, m)| on(&format!("e{i}"), "X", *m, 8)).collect();
        let p = build(&all, None, &Gear::default());
        assert!(p.drills().count() > 0);
        for d in p.drills() {
            for s in [&d.name, &d.prescription, &d.why] { assert!(!s.contains('—') && !s.contains('!'), "{s}"); }
            assert!(d.why.split(' ').count() <= 12);
        }
        // Every catalogue entry, not only the two a session picks.
        for m in MuscleGroup::ALL { for e in catalog(m) { assert!(!e.3.contains('—') && e.3.split(' ').count() <= 12); } }
    }

    #[test]
    fn every_mobility_drill_carries_a_dose_and_a_reason() {
        let all: Vec<WarmupLift> = MuscleGroup::ALL.iter().enumerate().map(|(i, m)| on(&format!("e{i}"), "X", *m, 10)).collect();
        for d in build(&all, None, &Gear::default()).drills() { assert!(!d.prescription.is_empty() && !d.why.is_empty() && !d.id.is_empty()); }
    }

    // ── Avex RS ──────────────────────────────────────────────────────────────

    /// RS_SPEC.md 3.2: before 20 lb sets, a set with the 10s; before four plates, two then three.
    #[test]
    fn spec_examples() {
        let g = Gear::default();
        let bench = WarmupLift::from_plan(&ExercisePlan::from_def(by_id("mwm-seated-bench-press").unwrap(), 3, "8-12"), Some(60.0));
        assert_eq!(loads(&ramp_for(&bench, &g, false)), vec![30.0, 45.0]);
        let db = WarmupLift::from_plan(&ExercisePlan::from_def(by_id("db-bench-press").unwrap(), 3, "8-10"), Some(20.0));
        assert_eq!(loads(&ramp_for(&db, &g, false)), vec![10.0]);
    }

    /// The test the slice is held to: across the pool, owned gear lists, working loads on and off
    /// the owned list, every rep target and both warm states, no ramp set names a load not owned,
    /// and none reaches the working load or repeats.
    #[test]
    fn no_ramp_set_names_a_load_not_owned() {
        let gears = [
            Gear::default(),
            Gear { dumbbells_lb: vec![10.0, 20.0, 25.0, 35.0], plate_lb: 15.0, stack_plates: Some(10) },
            Gear { dumbbells_lb: vec![20.0], plate_lb: 10.0, stack_plates: Some(3) },
        ];
        let mut checked = 0;
        for g in &gears {
            for def in crate::library::POOL {
                for working in [None, Some(10.0), Some(15.0), Some(20.0), Some(35.0), Some(45.0), Some(60.0), Some(67.5), Some(150.0), Some(400.0)] {
                    for reps in [1, 3, 5, 8, 10, 12, 15, 20, 30] {
                        for warm in [false, true] {
                            let l = WarmupLift { target_reps: reps, ..WarmupLift::from_plan(&ExercisePlan::from_def(def, 3, "8-12"), working) };
                            let ramp = ramp_for(&l, g, warm);
                            let mut last = 0.0;
                            for s in &ramp {
                                checked += 1;
                                let Some(lb) = s.load_lb else { continue };
                                assert!(g.is_available(def.unit, lb), "{} {lb} not owned", def.id);
                                assert!(lb < working.unwrap() && lb > last, "{} {lb}", def.id);
                                last = lb;
                            }
                        }
                    }
                }
            }
        }
        assert!(checked > 1000);
    }

    #[test]
    fn day_warmup_has_no_ramp_and_build_does() {
        let lifts = [on("a", "Squat", Quads, 5)];
        assert_eq!(day_warmup(&lifts, None).ramp().count(), 0);
        assert!(build(&lifts, None, &Gear::default()).ramp().count() > 0);
        assert_eq!(day_warmup(&lifts, None).steps, build(&lifts, None, &Gear::default()).drills().cloned().map(WarmupStep::Drill).collect::<Vec<_>>());
    }

    #[test]
    fn day_helpers() {
        assert_eq!(min_reps_of("8-10"), 8);
        assert_eq!(min_reps_of("10/leg"), 10);
        assert_eq!(min_reps_of("AMRAP"), 10);
        assert_eq!(day_working_lb(None, Some(20.0), Some(30.0)), Some(20.0));
        assert_eq!(suggester_working_lb(None, Some(10.0), Some(20.0)), Some(10.0));
        assert!(already_warm(Chest, [(Back, true), (Chest, true)]) && !already_warm(Chest, [(Chest, false)]));
        let d = |s: &str| s.parse::<jiff::civil::Date>().unwrap();
        assert_eq!(warmup_off_until(d("2026-12-01"), WarmupOff::Today), d("2026-12-02"));
        assert_eq!(warmup_off_until(d("2026-12-01"), WarmupOff::ThisWeek), d("2026-12-07"));
        assert_eq!(warmup_off_until(d("2026-12-07"), WarmupOff::ThisWeek), d("2026-12-14")); // a Monday: next week's
        assert!(warmup_auto_skipped(5, 10) && !warmup_auto_skipped(10, 10));
        let set = &ramp_for(&lift(Plates, Some(60.0), 8), &Gear::default(), false)[0];
        assert_eq!(ramp_row(0, set, 15.0), ("SET 1".into(), "2 plates × 8".into(), "50% · 30S".into()));
    }

    // From ui/gym/train/components/WarmupSeedTextTest.kt (pounds only; its kg cases are left out).
    #[test]
    fn a_plate_machine_seeds_a_plate_count_not_the_stored_pounds() {
        assert_eq!(suggester_seed_text(60.0, Plates, 15.0), "4");
        assert_eq!(suggester_seed_text(67.5, Plates, 15.0), "4.5");
        assert_eq!(suggester_seed_text(60.0, Plates, 20.0), "3");
    }

    #[test]
    fn every_other_exercise_seeds_the_display_unit_weight() { assert_eq!(suggester_seed_text(60.0, Dumbbell, 15.0), "60"); }

    #[test]
    fn an_unusable_plate_weight_falls_back_to_pounds_instead_of_infinity() { assert_eq!(suggester_seed_text(60.0, Plates, 0.0), "60"); }
}

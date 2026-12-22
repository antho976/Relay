//! Rest recommendations and the session-length estimate (`program/SessionEstimate.kt`): the one
//! pricing rule behind the day card's "~min", the generator's session-length ceiling and the
//! workout's "I have N minutes" fit. The rest timer itself is a later slice.

use crate::library::{ExerciseTag, MuscleGroup};
use crate::program::{DayPlan, ExercisePlan};

const BIG_MUSCLES: [MuscleGroup; 5] = [MuscleGroup::Chest, MuscleGroup::Back, MuscleGroup::Quads, MuscleGroup::Hamstrings, MuscleGroup::Glutes];
/// What one working set is assumed to take on the clock.
pub const WORK_SECONDS_PER_SET: u32 = 45;
/// The warm-up allowance an estimate adds on top of the working sets.
pub const WARMUP_ALLOWANCE_SECONDS: u32 = 300;
pub const COMPOUND_REST: u32 = 120;
pub const ISOLATION_REST: u32 = 90;
/// Extra rest a genuinely heavy compound set earns.
pub const HEAVY_REST_BONUS: u32 = 60;
/// The most reps a set may have had and still count as heavy.
pub const HEAVY_MAX_REPS: u32 = 6;
/// The session lengths offered, in minutes; `None` is "Any".
pub const SESSION_LENGTH_CHOICES: [Option<u32>; 6] = [Some(30), Some(45), Some(60), Some(75), Some(90), None];

/// Compound by tag; a tagless plan falls back to the muscle's size.
pub fn is_compound(plan: &ExercisePlan) -> bool {
    if !plan.tags.is_empty() { plan.tags.contains(&ExerciseTag::Compound) } else { BIG_MUSCLES.contains(&plan.muscle) }
}

/// Rest after a set: the compound or isolation base, plus the heavy bonus. `performed_reps` is the
/// set's rep count when known; a heavy plan performed for many reps is not a heavy set.
pub fn rest_seconds(plan: &ExercisePlan, compound_base: u32, isolation_base: u32, performed_reps: Option<u32>) -> u32 {
    (if is_compound(plan) { compound_base } else { isolation_base }) + heavy_bonus(plan, performed_reps)
}

/// [`rest_seconds`] with the canonical bases.
pub fn default_rest_seconds(plan: &ExercisePlan) -> u32 { rest_seconds(plan, COMPOUND_REST, ISOLATION_REST, None) }

pub fn heavy_bonus(plan: &ExercisePlan, performed_reps: Option<u32>) -> u32 {
    let heavy_plan = is_compound(plan) && is_heavy(&plan.reps);
    let heavy_set = performed_reps.is_none_or(|r| (1..=HEAVY_MAX_REPS).contains(&r));
    if heavy_plan && heavy_set { HEAVY_REST_BONUS } else { 0 }
}

/// Rough whole-session minutes (work + rest + warm-up), to the nearest 5; an empty day is 0.
pub fn estimate_minutes(plan: &DayPlan, rest_for: impl Fn(&ExercisePlan) -> u32) -> u32 {
    if plan.exercises.is_empty() { return 0; }
    let work: u32 = plan.exercises.iter().map(|ex| exercise_seconds(ex.sets, rest_for(ex))).sum();
    let minutes = ((work + WARMUP_ALLOWANCE_SECONDS) as f64 / 60.0).round() as u32;
    (minutes + 2) / 5 * 5
}

/// One exercise on the clock: its working sets plus the rest between them (none after the last).
pub fn exercise_seconds(sets: u32, rest_seconds: u32) -> u32 {
    sets * WORK_SECONDS_PER_SET + sets.saturating_sub(1) * rest_seconds
}

/// A prescription whose whole numeric range ("4-6", "5") sits at [`HEAVY_MAX_REPS`] or fewer.
pub fn is_heavy(reps: &str) -> bool {
    let Some((lo, hi)) = numeric_range(reps.trim()) else { return false };
    let upper = hi.unwrap_or(lo);
    (1..=HEAVY_MAX_REPS as u64).contains(&upper)
}

/// `^(\d+)(?:-(\d+))?$`: the numbers of "8" or "8-12", or `None`. A number too long for a `u64`
/// reads as `None`, as Kotlin's `toIntOrNull` reads it as not heavy.
pub fn numeric_range(s: &str) -> Option<(u64, Option<u64>)> {
    let digits = |p: &str| (!p.is_empty() && p.bytes().all(|b| b.is_ascii_digit())).then(|| p.parse::<u64>().ok()).flatten();
    match s.split_once('-') {
        Some((a, b)) => Some((digits(a)?, Some(digits(b)?))),
        None => Some((digits(s)?, None)),
    }
}

pub fn session_length_label(minutes: Option<u32>) -> String { minutes.map_or("Any".into(), |m| m.to_string()) }

// Ported from program/SessionEstimateTest.kt (its generator test, deloadCutsVolume, is in
// `generator::tests`).
#[cfg(test)]
mod tests {
    use super::*;
    use crate::library::{Difficulty, ExerciseUnit};

    fn plan(tags: &[ExerciseTag], reps: &str, sets: u32) -> ExercisePlan {
        ExercisePlan {
            id: "x".into(), name: "X".into(), sets, reps: reps.into(), unit: ExerciseUnit::Dumbbell, muscle: MuscleGroup::Chest,
            difficulty: Difficulty::Beginner, note: String::new(), tags: tags.to_vec(), form_cue: None, equipment: vec![],
        }
    }

    #[test]
    fn compounds_rest_longer_than_isolation() {
        assert!(default_rest_seconds(&plan(&[ExerciseTag::Compound], "8-12", 3)) > default_rest_seconds(&plan(&[ExerciseTag::Isolation], "12-15", 3)));
    }

    #[test]
    fn heavy_reps_rest_longer_than_light() {
        assert!(default_rest_seconds(&plan(&[ExerciseTag::Compound], "4-6", 3)) > default_rest_seconds(&plan(&[ExerciseTag::Compound], "10-12", 3)));
    }

    #[test]
    fn non_numeric_reps_do_not_crash_rest() {
        for reps in ["AMRAP", "30-60s", "10/leg"] { assert!(default_rest_seconds(&plan(&[ExerciseTag::Bodyweight], reps, 3)) > 0); }
    }

    #[test]
    fn more_volume_means_longer_estimate() {
        let day = |sets| DayPlan {
            key: "d".into(), default_name: "D".into(), subtitle: String::new(), word: "D".into(), accent_hex: "#fff".into(),
            exercises: vec![plan(&[ExerciseTag::Compound], "8-12", sets)],
        };
        assert!(estimate_minutes(&day(5), default_rest_seconds) > estimate_minutes(&day(2), default_rest_seconds));
        let mut empty = day(0);
        empty.exercises.clear();
        assert_eq!(estimate_minutes(&empty, default_rest_seconds), 0);
    }

    #[test]
    fn a_heavy_plan_performed_for_many_reps_is_not_a_heavy_set() {
        let p = plan(&[ExerciseTag::Compound], "4-6", 3);
        assert_eq!(heavy_bonus(&p, Some(5)), HEAVY_REST_BONUS);
        assert_eq!(heavy_bonus(&p, Some(12)), 0);
        assert!(!is_heavy("6-10") && is_heavy(" 5 ") && !is_heavy("0") && !is_heavy("99999999999999999999"));
        assert_eq!(session_length_label(None), "Any");
    }
}

//! The recovery guard (`domain/schedule/TrainingRecovery.kt`): a full day between two exposures of
//! a muscle, counting a compound's secondary muscles by its movement pattern. It governs which day
//! is suggested, not the program's shape: the Kotlin generator does not call it.

use crate::library::{self, ExerciseTag, MovementPattern, MuscleGroup};
use crate::program::{DayPlan, ExercisePlan};
use jiff::civil::Date;
use std::collections::{BTreeMap, BTreeSet};

/// The muscles a compound of this pattern also works, its own included where Kotlin lists it.
pub fn secondary_muscles(pattern: MovementPattern) -> &'static [MuscleGroup] {
    use MuscleGroup::*;
    match pattern {
        MovementPattern::HorizontalPush => &[Chest, Triceps, Shoulders],
        MovementPattern::VerticalPush => &[Shoulders, Triceps],
        MovementPattern::HorizontalPull => &[Back, Biceps, RearDelts],
        MovementPattern::VerticalPull => &[Back, Biceps],
        MovementPattern::Squat | MovementPattern::Lunge => &[Quads, Glutes],
        MovementPattern::Hinge => &[Hamstrings, Glutes],
        _ => &[],
    }
}

/// The muscles one exercise works: its own, plus a compound's secondaries. The definition is found
/// by id, then by name; a plan neither finds counts its own tags and no secondaries.
pub fn exercise_muscles(ex: &ExercisePlan) -> BTreeSet<MuscleGroup> {
    let def = library::by_id(&ex.id).or_else(|| library::by_name(&ex.name));
    let compound = def.map_or(ex.tags.contains(&ExerciseTag::Compound), |d| d.has_tag(ExerciseTag::Compound));
    let mut out: BTreeSet<MuscleGroup> = match def {
        Some(d) if compound => secondary_muscles(d.pattern()).iter().copied().collect(),
        _ => BTreeSet::new(),
    };
    out.insert(ex.muscle);
    out
}

/// Kotlin `TrainingRecovery.muscles`: every muscle a day works.
pub fn muscles(day: &DayPlan) -> BTreeSet<MuscleGroup> { day.exercises.iter().flat_map(exercise_muscles).collect() }

/// Days from `today` until each day of the program may be suggested again (0, 1 or 2), from the
/// days completed (`(day key, date)`). A completed key the program no longer has cools the whole
/// plan, as in Kotlin.
pub fn days_until_recovered(days: &[DayPlan], completed: &[(String, Date)], today: Date) -> BTreeMap<String, i32> {
    let by_day: BTreeMap<&str, BTreeSet<MuscleGroup>> = days.iter().map(|d| (d.key.as_str(), muscles(d))).collect();
    by_day.iter().map(|(key, mine)| {
        let wait = completed.iter().map(|(k, date)| {
            let age = today.since(*date).map_or(i64::MAX, |s| s.get_days() as i64);
            let shares = by_day.get(k.as_str()).is_none_or(|theirs| !theirs.is_disjoint(mine));
            if (0..=1).contains(&age) && shares { (2 - age) as i32 } else { 0 }
        }).max().unwrap_or(0);
        (key.to_string(), wait)
    }).collect()
}

// New tests: the Kotlin TrainingRecovery has its own test file outside program/, not in this
// slice's list; these hold the rules above.
#[cfg(test)]
mod tests {
    use super::*;
    use crate::program::ExercisePlan;
    use jiff::civil::date;

    fn day(key: &str, ids: &[&str]) -> DayPlan {
        DayPlan {
            key: key.into(), default_name: key.into(), subtitle: String::new(), word: String::new(), accent_hex: String::new(),
            exercises: ids.iter().map(|id| ExercisePlan::from_def(library::by_id(id).unwrap(), 3, "8-12")).collect(),
        }
    }

    #[test]
    fn a_press_works_triceps_and_shoulders_a_curl_only_biceps() {
        assert_eq!(muscles(&day("a", &["db-bench-press"])), BTreeSet::from([MuscleGroup::Chest, MuscleGroup::Triceps, MuscleGroup::Shoulders]));
        assert_eq!(muscles(&day("b", &["db-curl"])), BTreeSet::from([MuscleGroup::Biceps]));
    }

    #[test]
    fn a_day_sharing_a_muscle_waits_a_full_day() {
        let days = [day("push", &["db-bench-press"]), day("arms", &["db-overhead-tricep-ext"]), day("legs", &["goblet-squat"])];
        let today = date(2026, 12, 1);
        let wait = days_until_recovered(&days, &[("push".into(), date(2026, 11, 30))], today);
        assert_eq!(wait["push"], 1);
        assert_eq!(wait["arms"], 1);
        assert_eq!(wait["legs"], 0);
        let today_done = days_until_recovered(&days, &[("push".into(), today)], today);
        assert_eq!(today_done["arms"], 2);
        let old = days_until_recovered(&days, &[("push".into(), date(2026, 11, 28))], today);
        assert!(old.values().all(|w| *w == 0));
        let unknown = days_until_recovered(&days, &[("gone".into(), today)], today);
        assert!(unknown.values().all(|w| *w == 2));
    }
}

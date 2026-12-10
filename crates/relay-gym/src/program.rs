//! The program a generated plan becomes (`program/Program.kt`, `program/Types.kt`,
//! `program/GoalProfiles.kt`, `program/VolumeTargets.kt`, and `ProgramRepository.kt`'s
//! `ProgramSlot.toPlan` and `archetypeMeta`).
//!
//! An [`ExercisePlan`] names no load, as in Kotlin: the program says what to do and how many sets
//! and reps, and the weight for today comes from the progression (a later slice), through
//! [`crate::gear`]. Left out: the day's warm-up list (warm-ups are a later slice), the hard-coded
//! seed split (the owner's program is always a generated one) and the `Program` facade's
//! load/readiness state, which belongs to the app.
//!
//! Goal, experience and emphasis stay the strings Kotlin stores (`"build_muscle"`,
//! `"intermediate"`, `"balanced"`): Kotlin reads any value it does not know as the default, so they
//! are not closed enums.

use crate::library::{Difficulty, Equipment, ExerciseDef, ExerciseTag, ExerciseUnit, MovementPattern, MuscleGroup};
use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;

/// Kotlin `RepScheme`: a slot's job, which doubles as its priority when sets are trimmed.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "SCREAMING_SNAKE_CASE")]
pub enum RepScheme { Strength, Hypertrophy, Pump }

impl RepScheme {
    /// The scheme's default range.
    pub fn reps(self) -> &'static str {
        match self { Self::Strength => "6-10", Self::Hypertrophy => "8-12", Self::Pump => "12-15" }
    }
}

/// A day's target slot: a muscle, its job and an optional preferred movement pattern.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, schemars::JsonSchema)]
pub struct MuscleSlot {
    pub muscle: MuscleGroup,
    pub scheme: RepScheme,
    pub pattern: Option<MovementPattern>,
    /// New in Avex RS: the slot is the back's but filled from the lower-back lifts
    /// ([`crate::library::LOWER_BACK_IDS`]), whatever muscle each is filed under. No Kotlin
    /// template sets it; [`crate::splits::adapt`] does.
    #[serde(default)]
    pub lower_back: bool,
}

/// A day's shape within a split; the generator fills it.
#[derive(Debug, Clone, PartialEq, Eq, Hash, Serialize, Deserialize, schemars::JsonSchema)]
pub struct DayArchetype {
    pub key: String,
    pub name: String,
    pub word: String,
    pub accent_hex: String,
    pub targets: Vec<MuscleSlot>,
}

/// One movement the generator placed: the library id, its sets and its rep text.
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
pub struct GeneratedExercise {
    pub lib_id: String,
    pub sets: u32,
    pub reps: String,
}

#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
pub struct GeneratedDay {
    pub key: String,
    pub name: String,
    pub word: String,
    pub accent_hex: String,
    pub archetype: String,
    pub exercises: Vec<GeneratedExercise>,
}

/// Kotlin `ExercisePlan`: one exercise of a day, as the workout screen reads it.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize, schemars::JsonSchema)]
pub struct ExercisePlan {
    pub id: String,
    pub name: String,
    pub sets: u32,
    /// A display string: "8-12", "10/leg", "AMRAP", "30-60s".
    pub reps: String,
    pub unit: ExerciseUnit,
    pub muscle: MuscleGroup,
    pub difficulty: Difficulty,
    pub note: String,
    pub tags: Vec<ExerciseTag>,
    pub form_cue: Option<String>,
    pub equipment: Vec<Equipment>,
}

impl ExercisePlan {
    /// Kotlin `ExerciseDef.toPlan()`, with the program's sets and reps (`ProgramSlot.toPlan`).
    pub fn from_def(def: &ExerciseDef, sets: u32, reps: &str) -> Self {
        ExercisePlan {
            id: def.id.into(), name: def.name.into(), sets, reps: reps.into(), unit: def.unit, muscle: def.muscle,
            difficulty: def.difficulty, note: def.note.into(), tags: def.tags.to_vec(),
            form_cue: def.form_cue.map(Into::into), equipment: def.equipment.to_vec(),
        }
    }
}

/// Kotlin `DayPlan` without its warm-up list.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize, schemars::JsonSchema)]
pub struct DayPlan {
    pub key: String,
    pub default_name: String,
    pub subtitle: String,
    pub word: String,
    pub accent_hex: String,
    pub exercises: Vec<ExercisePlan>,
}

/// A generated week as the app holds it (`ProgramRepository.loadIntoFacade`): each placed id
/// resolved against the library. An id the library does not know becomes Kotlin's placeholder
/// (dumbbell, chest, beginner) rather than being dropped.
pub fn to_day_plans(days: &[GeneratedDay]) -> Vec<DayPlan> {
    days.iter().map(|d| DayPlan {
        key: d.key.clone(), default_name: d.name.clone(), subtitle: day_subtitle(&d.key, &d.archetype),
        word: d.word.clone(), accent_hex: d.accent_hex.clone(),
        exercises: d.exercises.iter().map(|ex| match crate::library::by_id(&ex.lib_id) {
            Some(def) => ExercisePlan::from_def(def, ex.sets, &ex.reps),
            None => ExercisePlan {
                id: ex.lib_id.clone(), name: ex.lib_id.clone(), sets: ex.sets, reps: ex.reps.clone(),
                unit: ExerciseUnit::Dumbbell, muscle: MuscleGroup::Chest, difficulty: Difficulty::Beginner,
                note: String::new(), tags: Vec::new(), form_cue: None, equipment: Vec::new(),
            },
        }).collect(),
    }).collect()
}

/// The day card's subtitle: the seed split's copy for its four keys, otherwise derived from the
/// archetype (`ProgramRepository.archetypeMeta`).
pub fn day_subtitle(key: &str, archetype: &str) -> String {
    let seed = match key {
        "upper-a" => Some("Push-leaning · Size focus"), "lower-a" => Some("Quad-leaning"),
        "upper-b" => Some("Pull-leaning · Arm emphasis"), "lower-b" => Some("Hamstring & glute-leaning"),
        _ => None,
    };
    if let Some(s) = seed { return s.into(); }
    match archetype.split('-').next().unwrap_or("").to_lowercase().as_str() {
        "push" => "Push-leaning · chest, shoulders, triceps".into(),
        "pull" => "Pull-leaning · back & biceps".into(),
        "legs" => "Legs · quads, hamstrings, glutes".into(),
        "upper" => "Upper body".into(),
        "lower" => "Lower body".into(),
        "fb" => "Full body".into(),
        "arms" => "Arms & delts".into(),
        _ => {
            let s = archetype.replace('-', " ");
            let mut c = s.chars();
            c.next().map_or(String::new(), |f| f.to_uppercase().chain(c).collect())
        }
    }
}

/// Kotlin `VolumeTargets.plannedWeeklySetsByMuscle`: the committed plan's sets per muscle.
pub fn planned_weekly_sets_by_muscle(days: &[DayPlan]) -> BTreeMap<MuscleGroup, u32> {
    let mut out = BTreeMap::new();
    for ex in days.iter().flat_map(|d| &d.exercises) { *out.entry(ex.muscle).or_insert(0) += ex.sets; }
    out
}

/// Kotlin `GoalProfiles`: what the goal and experience answers do to the plan.
pub mod goal_profiles {
    use super::RepScheme;
    use crate::library::Difficulty;

    /// The rep range for a slot's scheme under `goal`: `get_stronger` goes heavier, every other goal
    /// keeps the scheme's range.
    pub fn reps(goal: &str, scheme: RepScheme) -> &'static str {
        match (goal, scheme) {
            ("get_stronger", RepScheme::Strength) => "4-6",
            ("get_stronger", RepScheme::Hypertrophy) => "6-8",
            ("get_stronger", RepScheme::Pump) => "8-12",
            _ => scheme.reps(),
        }
    }

    /// The hardest movement an experience level is handed: beginners skip ADVANCED.
    pub fn max_difficulty(experience: &str) -> Difficulty {
        if experience == "beginner" { Difficulty::Intermediate } else { Difficulty::Advanced }
    }

    /// Per-set volume multiplier.
    pub fn volume_factor(experience: &str) -> f64 {
        match experience { "beginner" => 0.8, "advanced" => 1.25, _ => 1.0 }
    }
}

// Ported from program/VolumeTargetsTest.kt and program/GoalProfilesTest.kt.
#[cfg(test)]
mod tests {
    use super::*;

    fn plan(id: &str, muscle: MuscleGroup, sets: u32) -> ExercisePlan {
        ExercisePlan {
            id: id.into(), name: id.into(), sets, reps: "8-12".into(), unit: ExerciseUnit::Dumbbell, muscle,
            difficulty: Difficulty::Beginner, note: String::new(), tags: vec![], form_cue: None, equipment: vec![],
        }
    }

    fn day(key: &str, exercises: Vec<ExercisePlan>) -> DayPlan {
        DayPlan { key: key.into(), default_name: key.into(), subtitle: String::new(), word: String::new(), accent_hex: String::new(), exercises }
    }

    // VolumeTargetsTest
    #[test]
    fn sums_slot_sets_per_muscle_across_the_week() {
        let days = vec![
            day("upper", vec![plan("bench", MuscleGroup::Chest, 4), plan("fly", MuscleGroup::Chest, 3), plan("row", MuscleGroup::Back, 4)]),
            day("lower", vec![plan("squat", MuscleGroup::Quads, 4), plan("press2", MuscleGroup::Chest, 3)]),
        ];
        let planned = planned_weekly_sets_by_muscle(&days);
        assert_eq!(planned[&MuscleGroup::Chest], 10);
        assert_eq!(planned[&MuscleGroup::Back], 4);
        assert_eq!(planned[&MuscleGroup::Quads], 4);
    }

    #[test]
    fn empty_program_empty_targets() { assert!(planned_weekly_sets_by_muscle(&[]).is_empty()); }

    // GoalProfilesTest
    #[test]
    fn goal_shifts_rep_ranges() {
        assert_eq!(goal_profiles::reps("get_stronger", RepScheme::Strength), "4-6");
        assert_eq!(goal_profiles::reps("lose_weight", RepScheme::Pump), "12-15");
        assert_eq!(goal_profiles::reps("build_muscle", RepScheme::Hypertrophy), RepScheme::Hypertrophy.reps());
        assert_eq!(goal_profiles::reps("general_fitness", RepScheme::Strength), RepScheme::Strength.reps());
    }

    #[test]
    fn beginner_skips_advanced_and_does_less_volume() {
        assert_eq!(goal_profiles::max_difficulty("beginner"), Difficulty::Intermediate);
        assert_eq!(goal_profiles::max_difficulty("advanced"), Difficulty::Advanced);
        assert!(goal_profiles::volume_factor("beginner") < goal_profiles::volume_factor("intermediate"));
        assert!(goal_profiles::volume_factor("advanced") > goal_profiles::volume_factor("intermediate"));
    }

    #[test]
    fn subtitles_follow_the_seed_keys_then_the_archetype() {
        assert_eq!(day_subtitle("upper-a", "upper-a"), "Push-leaning · Size focus");
        assert_eq!(day_subtitle("push-b", "push-b"), "Push-leaning · chest, shoulders, triceps");
        assert_eq!(day_subtitle("core-calves", "core-calves"), "Core calves");
    }

    #[test]
    fn enums_serialize_as_kotlin_constant_names() {
        assert_eq!(serde_json::to_value(RepScheme::Hypertrophy).unwrap(), "HYPERTROPHY");
    }
}

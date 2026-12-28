//! The exercise library as Avex has it (`program/ExerciseLibrary.kt`, `program/Types.kt`,
//! `program/Program.kt`), cut to the owner's pool: `ExerciseLibrary.DEVELOPER_FROZEN_IDS`, the
//! MWM-989 home gym with a flat bench and dumbbells, 58 movements. Definitions outside the pool are
//! left out, so [`POOL`] is the whole library here and in Kotlin's `all` order (best pick first per
//! muscle, as the swap picker shows them).
//!
//! Every enum serializes as its Kotlin constant name, because the Kotlin app's backups hold them.
//! The definitions below were copied from the Kotlin by a script, field for field.

use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, PartialOrd, Ord, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "SCREAMING_SNAKE_CASE")]
pub enum MuscleGroup { Chest, Back, Shoulders, RearDelts, Biceps, Triceps, Quads, Hamstrings, Glutes, Calves, Core }

impl MuscleGroup {
    pub const ALL: [MuscleGroup; 11] = [
        Self::Chest, Self::Back, Self::Shoulders, Self::RearDelts, Self::Biceps, Self::Triceps,
        Self::Quads, Self::Hamstrings, Self::Glutes, Self::Calves, Self::Core,
    ];
    /// Kotlin's `code`, the React prototype's string.
    pub fn code(self) -> &'static str {
        match self {
            Self::Chest => "chest", Self::Back => "back", Self::Shoulders => "shoulders",
            Self::RearDelts => "rear-delts", Self::Biceps => "biceps", Self::Triceps => "triceps",
            Self::Quads => "quads", Self::Hamstrings => "hamstrings", Self::Glutes => "glutes",
            Self::Calves => "calves", Self::Core => "core",
        }
    }
    pub fn display_name(self) -> &'static str {
        match self {
            Self::Chest => "Chest", Self::Back => "Back", Self::Shoulders => "Shoulders",
            Self::RearDelts => "Rear Delts", Self::Biceps => "Biceps", Self::Triceps => "Triceps",
            Self::Quads => "Quads", Self::Hamstrings => "Hamstrings", Self::Glutes => "Glutes",
            Self::Calves => "Calves", Self::Core => "Core",
        }
    }
    pub fn from_code(code: &str) -> Option<Self> { Self::ALL.into_iter().find(|m| m.code() == code) }
}

/// How the load on an exercise is measured (Kotlin `ExerciseUnit`). A timed hold is not a unit in
/// Kotlin but a flag on the definition ([`ExerciseDef::timed`]); see [`crate::units`].
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "SCREAMING_SNAKE_CASE")]
pub enum ExerciseUnit { Dumbbell, Weight, Plates, Bodyweight }

impl ExerciseUnit {
    pub const ALL: [ExerciseUnit; 4] = [Self::Dumbbell, Self::Weight, Self::Plates, Self::Bodyweight];
    pub fn code(self) -> &'static str {
        match self { Self::Dumbbell => "db", Self::Weight => "wt", Self::Plates => "plates", Self::Bodyweight => "bw" }
    }
    pub fn display(self) -> &'static str {
        match self { Self::Dumbbell | Self::Weight => "lb", Self::Plates => "plates", Self::Bodyweight => "BW" }
    }
    pub fn from_code(code: &str) -> Option<Self> { Self::ALL.into_iter().find(|u| u.code() == code) }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "SCREAMING_SNAKE_CASE")]
pub enum Difficulty { Beginner, Intermediate, Advanced }

impl Difficulty {
    pub fn code(self) -> &'static str {
        match self { Self::Beginner => "beginner", Self::Intermediate => "intermediate", Self::Advanced => "advanced" }
    }
    pub fn display_name(self) -> &'static str {
        match self { Self::Beginner => "Beginner", Self::Intermediate => "Intermediate", Self::Advanced => "Advanced" }
    }
    pub fn from_code(code: &str) -> Option<Self> {
        [Self::Beginner, Self::Intermediate, Self::Advanced].into_iter().find(|d| d.code() == code)
    }
}

/// Every Kotlin `Equipment` constant, in Kotlin's order, though the pool uses only a few: a stored
/// equipment set from a backup may name any of them.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "SCREAMING_SNAKE_CASE")]
pub enum Equipment {
    Dumbbells, Barbell, SquatRack, SmithMachine, TrapBar, EzBar, Kettlebell, ResistanceBand, Cable,
    PullUpBar, Bench, InclineBench, DipStation, Suspension, AbWheel, BodyweightOnly, Machine,
}

impl Equipment {
    pub fn display(self) -> &'static str {
        match self {
            Self::Dumbbells => "Dumbbells", Self::Barbell => "Barbell", Self::SquatRack => "Squat / power rack",
            Self::SmithMachine => "Smith machine", Self::TrapBar => "Trap / hex bar", Self::EzBar => "EZ-bar",
            Self::Kettlebell => "Kettlebell", Self::ResistanceBand => "Resistance bands", Self::Cable => "Cable machine",
            Self::PullUpBar => "Pull-up bar", Self::Bench => "Flat bench", Self::InclineBench => "Incline bench",
            Self::DipStation => "Dip bars", Self::Suspension => "Suspension trainer", Self::AbWheel => "Ab wheel",
            Self::BodyweightOnly => "Bodyweight only", Self::Machine => "Machine",
        }
    }
}

/// The owner's gear as Kotlin's Developer's preset names it (`FrozenPresetTest.mwmGear`).
pub const MWM_GEAR: [Equipment; 4] = [Equipment::Dumbbells, Equipment::Bench, Equipment::Cable, Equipment::Machine];

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "SCREAMING_SNAKE_CASE")]
pub enum ExerciseTag { Compound, Isolation, Machine, FreeWeight, Bodyweight }

impl ExerciseTag {
    pub fn display(self) -> &'static str {
        match self {
            Self::Compound => "Compound", Self::Isolation => "Isolation", Self::Machine => "Machine",
            Self::FreeWeight => "Free Weight", Self::Bodyweight => "Bodyweight",
        }
    }
}

/// Kotlin `MovementPattern`, in its order: compound patterns first, then the single-joint families,
/// then the catch-all.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, PartialOrd, Ord, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "SCREAMING_SNAKE_CASE")]
pub enum MovementPattern {
    HorizontalPush, VerticalPush, HorizontalPull, VerticalPull, Squat, Hinge, Lunge, Core,
    Fly, LateralRaise, RearDelt, Pullover, Curl, TricepExtension, Pushdown,
    LegExtension, LegCurl, HipThrust, Kickback, CalfRaise,
    Isolation,
}

impl MovementPattern {
    /// A single-joint family or the catch-all, never a compound pattern (`ordinal >= FLY.ordinal`).
    pub fn is_isolation(self) -> bool { self >= Self::Fly }
}

/// Kotlin `ProblemArea`, ordered anatomically as the chips show them.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "SCREAMING_SNAKE_CASE")]
pub enum ProblemArea { Neck, Shoulders, Elbows, Wrists, LowerBack, Hips, Knees, Ankles }

impl ProblemArea {
    pub fn code(self) -> &'static str {
        match self {
            Self::Neck => "neck", Self::Shoulders => "shoulders", Self::Elbows => "elbows", Self::Wrists => "wrists",
            Self::LowerBack => "lower_back", Self::Hips => "hips", Self::Knees => "knees", Self::Ankles => "ankles",
        }
    }
    pub fn display_name(self) -> &'static str {
        match self {
            Self::Neck => "Neck", Self::Shoulders => "Shoulders", Self::Elbows => "Elbows", Self::Wrists => "Wrists",
            Self::LowerBack => "Lower back", Self::Hips => "Hips", Self::Knees => "Knees", Self::Ankles => "Ankles",
        }
    }
}

/// One movement, with every field Kotlin's `ExerciseDef` carries.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct ExerciseDef {
    pub id: &'static str,
    pub name: &'static str,
    pub muscle: MuscleGroup,
    /// Equipment required. Empty = none.
    pub equipment: &'static [Equipment],
    pub unit: ExerciseUnit,
    pub tags: &'static [ExerciseTag],
    pub difficulty: Difficulty,
    pub default_sets: u32,
    /// A display string ("8-10", "10/leg", "AMRAP", "30-60s").
    pub default_reps: &'static str,
    pub form_cue: Option<&'static str>,
    pub note: &'static str,
    pub muscle_target: Option<&'static str>,
    pub why: Option<&'static str>,
    pub when_to_use: Option<&'static str>,
    /// A bodyweight stand-in the generator uses only when nothing equipped covers the muscle.
    pub fallback_only: bool,
    /// Relative selection weight in generation (1.0 normal).
    pub pick_bias: f64,
    /// Logged as a held duration in seconds instead of reps; kept out of every weight × reps stat.
    pub timed: bool,
    /// The generator keeps [`Self::default_reps`] instead of the slot's range.
    pub fixed_reps: bool,
}

impl ExerciseDef {
    /// Kotlin `curatedOnly`: the plate-count MWM-989 stations.
    pub fn curated_only(&self) -> bool { self.unit == ExerciseUnit::Plates }
    pub fn has_tag(&self, tag: ExerciseTag) -> bool { self.tags.contains(&tag) }
    pub fn pattern(&self) -> MovementPattern { pattern_of(self.id) }
    pub fn contraindications(&self) -> &'static [ProblemArea] { contraindications_of(self.id) }
}

/// The pool's ids exactly as `ExerciseLibrary.DEVELOPER_FROZEN_IDS` lists them.
pub const DEVELOPER_FROZEN_IDS: [&str; 58] = [
    "db-bench-press", "mwm-seated-bench-press", "db-fly", "push-up",
    "mwm-wide-lat-pulldown", "db-row", "mwm-close-grip-pulldown", "mwm-straight-arm-pulldown",
    "db-pullover", "db-lateral-raise", "mwm-upright-row", "db-overhead-press",
    "db-front-raise", "mwm-front-delt-raise", "db-rear-delt-fly", "db-hammer-curl",
    "db-curl", "mwm-seated-bicep-curl", "db-concentration-curl", "mwm-standing-bicep-curl",
    "db-overhead-tricep-ext", "db-skull-crusher", "mwm-tricep-pushdown", "close-grip-db-press",
    "bench-dip", "diamond-push-up", "goblet-squat", "db-squat",
    "db-bulgarian-split-squat", "db-reverse-lunge", "db-step-up", "leg-extension",
    "mwm-inner-thigh", "db-romanian-deadlift", "db-stiff-leg-deadlift", "leg-curl",
    "db-single-leg-rdl", "db-walking-lunge", "db-glute-bridge", "mwm-leg-kickback",
    "mwm-outer-leg-kick", "standing-calf-raise", "seated-calf-raise", "single-leg-calf-raise",
    "plank", "mwm-high-pulley-crunch", "mwm-oblique-side-bend", "lying-leg-raise",
    "bw-inverted-row", "bw-superman", "bw-pike-push-up", "bw-prone-reverse-fly",
    "bw-doorframe-curl", "bw-squat", "bw-reverse-lunge", "bw-good-morning",
    "bw-sliding-leg-curl", "bw-single-leg-glute-bridge",
];

/// New in Avex RS (Kotlin has no lower-back group and files each of these under the muscle it
/// moves most): the pool's lifts whose own target names the lower back. The hinge with the
/// dumbbells and its bodyweight stand-in are hamstring lifts to Kotlin, the extension on the
/// floor a back lift. A week without the legs keeps them for the back
/// ([`crate::splits::adapt`]); the stiff-leg deadlift and the one-leg hinge are there for the
/// hamstrings and go with the legs.
pub const LOWER_BACK_IDS: [&str; 3] = ["db-romanian-deadlift", "bw-good-morning", "bw-superman"];

pub fn trains_lower_back(id: &str) -> bool { LOWER_BACK_IDS.contains(&id) }

/// Every lift Avex RS can plan, swap to or log: Kotlin's pool, then [`EXTRA`]. The Kotlin
/// generator's port draws from [`POOL`] alone, so its picks stay Kotlin's.
pub fn all() -> impl Iterator<Item = &'static ExerciseDef> { POOL.iter().chain(EXTRA) }

/// Kotlin `byId`, over [`all`].
pub fn by_id(id: &str) -> Option<&'static ExerciseDef> { all().find(|d| d.id == id) }

/// Kotlin `byName`, over [`all`].
pub fn by_name(name: &str) -> Option<&'static ExerciseDef> { all().find(|d| d.name == name) }

/// Kotlin `forMuscle`, in library order.
pub fn for_muscle(muscle: MuscleGroup) -> impl Iterator<Item = &'static ExerciseDef> {
    all().filter(move |d| d.muscle == muscle)
}

/// Kotlin `patternOf`: an id the map does not list is [`MovementPattern::Isolation`].
pub fn pattern_of(id: &str) -> MovementPattern {
    if id == LOW_ROW { return MovementPattern::HorizontalPull; }
    PATTERNS.iter().find(|(k, _)| *k == id).map_or(MovementPattern::Isolation, |(_, p)| *p)
}

/// Kotlin `contraindicationsOf`: the problem areas a movement stresses, empty when unlisted.
pub fn contraindications_of(id: &str) -> &'static [ProblemArea] {
    CONTRAINDICATIONS.iter().find(|(k, _)| *k == id).map_or(&[], |(_, a)| a)
}

/// Kotlin `isAvailable`: no equipment configured (empty) means all; otherwise every required item
/// is on hand, `BODYWEIGHT_ONLY` always counting as on hand.
pub fn is_available(def: &ExerciseDef, available: &[Equipment]) -> bool {
    available.is_empty() || def.equipment.iter().all(|e| *e == Equipment::BodyweightOnly || available.contains(e))
}

/// Kotlin `swapCandidates` with the frozen pool: the pool's movements for `muscle` minus the
/// disliked ones, in library order. With a freeze Kotlin ignores the equipment, so this takes none.
pub fn swap_candidates<'a>(muscle: MuscleGroup, disliked: &'a [&str]) -> impl Iterator<Item = &'static ExerciseDef> + 'a {
    for_muscle(muscle).filter(move |d| !disliked.contains(&d.id))
}

/// The movement pattern of each pool id the Kotlin map lists (the map's entries for ids outside
/// the pool are left out). Unlisted ids read as [`MovementPattern::Isolation`].
pub const PATTERNS: &[(&str, MovementPattern)] = &[
    ("db-bench-press", MovementPattern::HorizontalPush),
    ("mwm-seated-bench-press", MovementPattern::HorizontalPush),
    ("push-up", MovementPattern::HorizontalPush),
    ("close-grip-db-press", MovementPattern::HorizontalPush),
    ("diamond-push-up", MovementPattern::HorizontalPush),
    ("db-overhead-press", MovementPattern::VerticalPush),
    ("bench-dip", MovementPattern::VerticalPush),
    ("db-front-raise", MovementPattern::VerticalPush),
    ("mwm-front-delt-raise", MovementPattern::VerticalPush),
    ("mwm-wide-lat-pulldown", MovementPattern::VerticalPull),
    ("mwm-close-grip-pulldown", MovementPattern::VerticalPull),
    ("db-row", MovementPattern::HorizontalPull),
    ("goblet-squat", MovementPattern::Squat),
    ("db-squat", MovementPattern::Squat),
    ("db-bulgarian-split-squat", MovementPattern::Lunge),
    ("db-reverse-lunge", MovementPattern::Lunge),
    ("db-step-up", MovementPattern::Lunge),
    ("db-walking-lunge", MovementPattern::Lunge),
    ("db-romanian-deadlift", MovementPattern::Hinge),
    ("db-stiff-leg-deadlift", MovementPattern::Hinge),
    ("db-single-leg-rdl", MovementPattern::Hinge),
    ("plank", MovementPattern::Core),
    ("mwm-high-pulley-crunch", MovementPattern::Core),
    ("lying-leg-raise", MovementPattern::Core),
    ("bw-inverted-row", MovementPattern::HorizontalPull),
    ("bw-pike-push-up", MovementPattern::VerticalPush),
    ("bw-squat", MovementPattern::Squat),
    ("bw-reverse-lunge", MovementPattern::Lunge),
    ("bw-good-morning", MovementPattern::Hinge),
    ("mwm-oblique-side-bend", MovementPattern::Core),
    ("mwm-upright-row", MovementPattern::LateralRaise),
    ("db-fly", MovementPattern::Fly),
    ("mwm-straight-arm-pulldown", MovementPattern::Pullover),
    ("db-pullover", MovementPattern::Pullover),
    ("db-lateral-raise", MovementPattern::LateralRaise),
    ("db-rear-delt-fly", MovementPattern::RearDelt),
    ("bw-prone-reverse-fly", MovementPattern::RearDelt),
    ("db-hammer-curl", MovementPattern::Curl),
    ("db-curl", MovementPattern::Curl),
    ("mwm-seated-bicep-curl", MovementPattern::Curl),
    ("db-concentration-curl", MovementPattern::Curl),
    ("mwm-standing-bicep-curl", MovementPattern::Curl),
    ("bw-doorframe-curl", MovementPattern::Curl),
    ("db-overhead-tricep-ext", MovementPattern::TricepExtension),
    ("db-skull-crusher", MovementPattern::TricepExtension),
    ("mwm-tricep-pushdown", MovementPattern::Pushdown),
    ("leg-extension", MovementPattern::LegExtension),
    ("leg-curl", MovementPattern::LegCurl),
    ("bw-sliding-leg-curl", MovementPattern::LegCurl),
    ("db-glute-bridge", MovementPattern::HipThrust),
    ("bw-single-leg-glute-bridge", MovementPattern::HipThrust),
    ("mwm-leg-kickback", MovementPattern::Kickback),
    ("standing-calf-raise", MovementPattern::CalfRaise),
    ("seated-calf-raise", MovementPattern::CalfRaise),
    ("single-leg-calf-raise", MovementPattern::CalfRaise),
];

/// The problem areas each pool movement stresses, from Kotlin's `contraindications` map.
pub const CONTRAINDICATIONS: &[(&str, &[ProblemArea])] = &[
    ("goblet-squat", &[ProblemArea::Knees, ProblemArea::Hips, ProblemArea::Ankles]),
    ("db-squat", &[ProblemArea::Knees, ProblemArea::Hips, ProblemArea::Ankles]),
    ("bw-squat", &[ProblemArea::Knees, ProblemArea::Hips, ProblemArea::Ankles]),
    ("db-bulgarian-split-squat", &[ProblemArea::Knees, ProblemArea::Hips, ProblemArea::Ankles]),
    ("db-reverse-lunge", &[ProblemArea::Knees, ProblemArea::Hips, ProblemArea::Ankles]),
    ("db-walking-lunge", &[ProblemArea::Knees, ProblemArea::Hips, ProblemArea::Ankles]),
    ("db-step-up", &[ProblemArea::Knees, ProblemArea::Hips, ProblemArea::Ankles]),
    ("bw-reverse-lunge", &[ProblemArea::Knees, ProblemArea::Hips, ProblemArea::Ankles]),
    ("leg-extension", &[ProblemArea::Knees]),
    ("db-romanian-deadlift", &[ProblemArea::LowerBack, ProblemArea::Hips]),
    ("db-stiff-leg-deadlift", &[ProblemArea::LowerBack, ProblemArea::Hips]),
    ("db-single-leg-rdl", &[ProblemArea::LowerBack, ProblemArea::Hips, ProblemArea::Ankles]),
    ("bw-good-morning", &[ProblemArea::LowerBack, ProblemArea::Hips]),
    ("db-row", &[ProblemArea::LowerBack]),
    ("mwm-inner-thigh", &[ProblemArea::Hips]),
    ("mwm-outer-leg-kick", &[ProblemArea::Hips]),
    ("db-overhead-press", &[ProblemArea::Shoulders, ProblemArea::Neck]),
    ("mwm-upright-row", &[ProblemArea::Shoulders, ProblemArea::Neck]),
    ("db-fly", &[ProblemArea::Shoulders]),
    ("db-pullover", &[ProblemArea::Shoulders]),
    ("db-front-raise", &[ProblemArea::Shoulders]),
    ("mwm-front-delt-raise", &[ProblemArea::Shoulders]),
    ("bench-dip", &[ProblemArea::Shoulders, ProblemArea::Wrists, ProblemArea::Elbows]),
    ("close-grip-db-press", &[ProblemArea::Elbows]),
    ("db-skull-crusher", &[ProblemArea::Elbows]),
    ("db-overhead-tricep-ext", &[ProblemArea::Elbows]),
    ("push-up", &[ProblemArea::Wrists]),
    ("diamond-push-up", &[ProblemArea::Wrists, ProblemArea::Elbows]),
    ("plank", &[ProblemArea::Wrists]),
    ("bw-pike-push-up", &[ProblemArea::Shoulders, ProblemArea::Wrists]),
    ("standing-calf-raise", &[ProblemArea::Ankles]),
    ("seated-calf-raise", &[ProblemArea::Ankles]),
    ("single-leg-calf-raise", &[ProblemArea::Ankles]),
];

/// [`EXTRA`]'s row on the machine.
pub const LOW_ROW: &str = "mwm-low-row";

/// Lifts the owner's gear does that Kotlin's frozen pool lacks (new, 2026-12-28). The pool had one
/// horizontal pull, the one-arm row, which stops at the heaviest dumbbell: 20 lb is light for a back
/// within weeks. The machine's low pulley rows with the lat bar, sitting on the floor (Marcy's own
/// guide to its stack gyms lists it), a plate at a time.
pub static EXTRA: &[ExerciseDef] = &[
    ExerciseDef {
        id: LOW_ROW, name: "Seated Low Row", muscle: MuscleGroup::Back,
        equipment: &[Equipment::Cable], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Compound, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "8-12", form_cue: Some("Sit on the floor, back straight, pull to your stomach"), note: "",
        muscle_target: Some("Middle of the back (between the shoulder blades) and lats"),
        why: Some("Lat bar on the MWM-989 low pulley. Sit on the floor facing the machine, knees bent, and pull the bar to your stomach. The stack goes up a plate at a time, so your back never runs out of weight."),
        when_to_use: Some("Your main row."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
];

/// The pool, in Kotlin's `ExerciseLibrary.all` order.
pub static POOL: &[ExerciseDef] = &[
    ExerciseDef {
        id: "db-bench-press", name: "DB Bench Press", muscle: MuscleGroup::Chest,
        equipment: &[Equipment::Dumbbells, Equipment::Bench], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "8-10", form_cue: Some("1-2 reps shy of failure"), note: "",
        muscle_target: Some("Whole chest (middle and lower)"),
        why: Some("The classic chest builder. Hits the whole muscle and lets you load it heavy as you grow."),
        when_to_use: Some("Default pick. If you can press dumbbells without shoulder pain, use this."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-seated-bench-press", name: "Seated Bench Press", muscle: MuscleGroup::Chest,
        equipment: &[Equipment::Machine], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Compound, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "8-12", form_cue: Some("MWM-989 chest press station"), note: "",
        muscle_target: Some("Whole chest, fixed path"),
        why: Some("The MWM-989 seated chest press. The machine guides the path so you can push hard without worrying about balancing the weight."),
        when_to_use: Some("Your main machine chest press."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-fly", name: "DB Fly", muscle: MuscleGroup::Chest,
        equipment: &[Equipment::Dumbbells, Equipment::Bench], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("Slight elbow bend, stretch then squeeze"), note: "",
        muscle_target: Some("Chest only (stretch + squeeze, no triceps)"),
        why: Some("The only move that isolates the chest with a loaded stretch. Pairs perfectly after any press because tired triceps can't steal the work."),
        when_to_use: Some("Second chest movement after a press, or when your triceps are fried."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "push-up", name: "Push-Up", muscle: MuscleGroup::Chest,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Compound, ExerciseTag::Bodyweight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "AMRAP", form_cue: Some("Feet elevated to make it harder"), note: "",
        muscle_target: Some("Whole chest + shoulders + triceps"),
        why: Some("No equipment needed. Feet on a bench makes it harder than regular push-ups."),
        when_to_use: Some("Equipment is in use, or as a warm-up before pressing."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-wide-lat-pulldown", name: "Wide Lat Pulldown", muscle: MuscleGroup::Back,
        equipment: &[Equipment::Machine], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Compound, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 4, default_reps: "8-12", form_cue: Some("Wide grip, pull to upper chest"), note: "",
        muscle_target: Some("Lats (the wing muscles on the sides of your back)"),
        why: Some("The MWM-989 lat pulldown. Builds back WIDTH — half of the V-taper. Easier to learn than pull-ups."),
        when_to_use: Some("Your main machine back exercise."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-row", name: "DB Row (1-arm)", muscle: MuscleGroup::Back,
        equipment: &[Equipment::Dumbbells, Equipment::Bench], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 4, default_reps: "8-12", form_cue: Some("Knee on bench, row to hip"), note: "",
        muscle_target: Some("One side of your back at a time"),
        why: Some("Fixes left/right imbalance. Place a knee on the bench, other foot on floor, row the DB to your hip."),
        when_to_use: Some("You notice one side does more work than the other. Or as a finisher."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-close-grip-pulldown", name: "Close-Grip Lat Pulldown", muscle: MuscleGroup::Back,
        equipment: &[Equipment::Machine], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Compound, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "10-12", form_cue: Some("Elbows tight, pull to upper chest"), note: "",
        muscle_target: Some("Lower lats + biceps assist"),
        why: Some("Narrow grip on the MWM-989 lat bar shifts the work to the lower lats and usually lets you pull more weight than the wide grip."),
        when_to_use: Some("Second pulldown variation. Alternate with the wide grip across the week."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-straight-arm-pulldown", name: "Straight-Arm Pulldown", muscle: MuscleGroup::Back,
        equipment: &[Equipment::Cable], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("Arms straight, sweep the bar to your thighs"), note: "",
        muscle_target: Some("Lats only (no biceps)"),
        why: Some("MWM-989 high pulley. Arms locked straight, sweep the bar down to your thighs — pure lat work with zero biceps, so the back does everything."),
        when_to_use: Some("Lat finisher, or when your biceps give out before your back does."),
        fallback_only: false, pick_bias: 0.7, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-pullover", name: "DB Pullover", muscle: MuscleGroup::Back,
        equipment: &[Equipment::Dumbbells, Equipment::Bench], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Intermediate,
        default_sets: 3, default_reps: "10-12", form_cue: Some("Lower the DB behind your head, big stretch"), note: "",
        muscle_target: Some("Lats + chest (deep stretch)"),
        why: Some("Lying across the bench, lower one DB behind your head and pull it back over. Old-school size builder with a huge lat stretch."),
        when_to_use: Some("Variety pick when rows and pulldowns feel stale."),
        fallback_only: false, pick_bias: 0.6, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-lateral-raise", name: "DB Lateral Raise", muscle: MuscleGroup::Shoulders,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 4, default_reps: "12-15", form_cue: Some("Priority — slow eccentric"), note: "",
        muscle_target: Some("Side delts (the cap on top of your shoulder that makes shoulders look WIDE)"),
        why: Some("The single best exercise for shoulder width. Big visual lever for looking built in a tee."),
        when_to_use: Some("Default pick. The shoulder exercise you should never skip."),
        fallback_only: false, pick_bias: 1.5, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-upright-row", name: "Upright Row", muscle: MuscleGroup::Shoulders,
        equipment: &[Equipment::Cable], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Compound, ExerciseTag::Machine], difficulty: Difficulty::Intermediate,
        default_sets: 3, default_reps: "10-12", form_cue: Some("Pull the bar up to your collarbone"), note: "",
        muscle_target: Some("Side delts + traps"),
        why: Some("MWM-989 low pulley with a straight bar. Pull it up the front of your body to your collarbone — hits the side delts and traps."),
        when_to_use: Some("A heavier compound option for the shoulders alongside laterals."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-overhead-press", name: "DB Overhead Press", muscle: MuscleGroup::Shoulders,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Intermediate,
        default_sets: 3, default_reps: "8-12", form_cue: Some("Press overhead, ribs down"), note: "",
        muscle_target: Some("Front delts + side delts"),
        why: Some("Builds strength and overall shoulder size. Compound movement, lots of muscle worked."),
        when_to_use: Some("You want to focus on shoulder STRENGTH, not just size. Or to add variety."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-front-raise", name: "DB Front Raise", muscle: MuscleGroup::Shoulders,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("Front delt, controlled"), note: "",
        muscle_target: Some("Front delts"),
        why: Some("Targets the front of the shoulder directly — raise the DBs straight out in front to shoulder height, controlled."),
        when_to_use: Some("Front delts lag, or for variety alongside laterals."),
        fallback_only: false, pick_bias: 0.35, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-front-delt-raise", name: "Front Delt Raise", muscle: MuscleGroup::Shoulders,
        equipment: &[Equipment::Cable], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("Raise the handle to shoulder height"), note: "",
        muscle_target: Some("Front delts"),
        why: Some("MWM-989 low pulley. Raise the handle straight out in front to shoulder height — targets the front of the shoulder with constant tension."),
        when_to_use: Some("Front delts lag, or for variety alongside laterals."),
        fallback_only: false, pick_bias: 0.35, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-rear-delt-fly", name: "Rear Delt DB Fly", muscle: MuscleGroup::RearDelts,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("Bent over, raise like wings"), note: "",
        muscle_target: Some("Back of shoulders"),
        why: Some("Bend over at the waist, raise dumbbells out to the sides like wings. Builds the rear shoulder and fixes posture."),
        when_to_use: Some("Default rear-delt and posture work."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-hammer-curl", name: "DB Hammer Curl", muscle: MuscleGroup::Biceps,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "10-12", form_cue: Some("Bicep + forearm"), note: "",
        muscle_target: Some("Bicep + forearm (palms facing each other)"),
        why: Some("Builds the bicep AND forearm. Forearms make your arm look thicker in short sleeves."),
        when_to_use: Some("Default pick. Works two muscles for the price of one."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-curl", name: "DB Curl", muscle: MuscleGroup::Biceps,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "10-12", form_cue: Some("No swinging"), note: "",
        muscle_target: Some("Whole bicep"),
        why: Some("The bread-and-butter bicep builder. Palms up, curl both DBs without swinging your elbows forward."),
        when_to_use: Some("Straightforward bicep work when you don't want to think about it."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-seated-bicep-curl", name: "Seated Bicep Curl", muscle: MuscleGroup::Biceps,
        equipment: &[Equipment::Machine], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "10-12", form_cue: Some("Arms braced on the pad"), note: "",
        muscle_target: Some("Whole bicep, strict"),
        why: Some("The MWM-989 seated curl station. Arms braced on the pad so it's all bicep — no swinging."),
        when_to_use: Some("You catch yourself swinging the weight on regular curls."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-concentration-curl", name: "DB Concentration Curl", muscle: MuscleGroup::Biceps,
        equipment: &[Equipment::Dumbbells, Equipment::Bench], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("Elbow braced on inner thigh"), note: "",
        muscle_target: Some("Bicep peak, one arm at a time"),
        why: Some("Sit on the bench, elbow braced on inner thigh, curl one arm. Classic bodybuilder finisher."),
        when_to_use: Some("End-of-workout finisher, or to fix arm size imbalance."),
        fallback_only: false, pick_bias: 0.7, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-standing-bicep-curl", name: "Standing Bicep Curl", muscle: MuscleGroup::Biceps,
        equipment: &[Equipment::Cable], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "10-12", form_cue: Some("Constant tension"), note: "",
        muscle_target: Some("Whole bicep, constant tension"),
        why: Some("MWM-989 low pulley with a bar. Curl standing — constant tension the whole movement."),
        when_to_use: Some("Variety. Often grows arms faster after months of just DB curls."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-overhead-tricep-ext", name: "DB Overhead Tricep Ext.", muscle: MuscleGroup::Triceps,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "10-12", form_cue: Some("Long head — biggest visual lever"), note: "",
        muscle_target: Some("Long head of tricep (the back of your arm)"),
        why: Some("The long head is the biggest part of the tricep and gives the back of your arm visible size."),
        when_to_use: Some("Default pick. Biggest bang-for-buck tricep exercise."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-skull-crusher", name: "DB Skull Crusher", muscle: MuscleGroup::Triceps,
        equipment: &[Equipment::Dumbbells, Equipment::Bench], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Intermediate,
        default_sets: 3, default_reps: "10-12", form_cue: Some("Tricep mass"), note: "",
        muscle_target: Some("Whole tricep, mass builder"),
        why: Some("Hits all three tricep heads. Builds raw tricep size."),
        when_to_use: Some("You want to load triceps heavier than overhead extensions allow."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-tricep-pushdown", name: "Tricep Pushdown", muscle: MuscleGroup::Triceps,
        equipment: &[Equipment::Cable], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("MWM-989 high pulley"), note: "",
        muscle_target: Some("Lateral head of tricep (the outer part)"),
        why: Some("MWM-989 high pulley with a bar. Push straight down to lock out — builds the outer tricep, most visible from the side."),
        when_to_use: Some("Default machine tricep exercise."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "close-grip-db-press", name: "Close-Grip DB Press", muscle: MuscleGroup::Triceps,
        equipment: &[Equipment::Dumbbells, Equipment::Bench], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "10-12", form_cue: Some("Hands close together"), note: "",
        muscle_target: Some("Triceps + chest"),
        why: Some("DB Bench Press with hands closer together. Compound — hits chest and triceps together."),
        when_to_use: Some("You want strength + size in one move. Good for short workouts."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "bench-dip", name: "Bench Dip", muscle: MuscleGroup::Triceps,
        equipment: &[Equipment::Bench], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Compound, ExerciseTag::Bodyweight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "AMRAP", form_cue: Some("Hands on the bench behind you"), note: "",
        muscle_target: Some("Triceps (bodyweight)"),
        why: Some("Hands on the bench behind you, slide your hips down and press back up. Loads the triceps with just your bodyweight."),
        when_to_use: Some("No DBs free, or as a tricep finisher."),
        fallback_only: false, pick_bias: 0.6, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "diamond-push-up", name: "Diamond Push-Up", muscle: MuscleGroup::Triceps,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Compound, ExerciseTag::Bodyweight], difficulty: Difficulty::Intermediate,
        default_sets: 3, default_reps: "AMRAP", form_cue: Some("Hands in a diamond shape"), note: "",
        muscle_target: Some("Triceps + inner chest"),
        why: Some("Push-up with hands close together in a diamond shape. No equipment needed."),
        when_to_use: Some("Tricep finisher, or no equipment available."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "goblet-squat", name: "Goblet Squat", muscle: MuscleGroup::Quads,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 4, default_reps: "10-12", form_cue: Some("Heaviest DB you have"), note: "",
        muscle_target: Some("Quads (front of thigh) + glutes"),
        why: Some("Easiest squat variation to learn. Holding the weight in front forces a good upright posture."),
        when_to_use: Some("Default pick until you have heavier DBs."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-squat", name: "DB Squat", muscle: MuscleGroup::Quads,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 4, default_reps: "8-12", form_cue: Some("DBs at your sides, sit deep"), note: "",
        muscle_target: Some("Quads + glutes, heavier than goblet"),
        why: Some("A dumbbell in each hand doubles the load a goblet squat allows — the natural progression once one DB stops being heavy enough."),
        when_to_use: Some("When goblet squats outgrow your heaviest single dumbbell."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-bulgarian-split-squat", name: "DB Bulgarian Split Squat", muscle: MuscleGroup::Quads,
        equipment: &[Equipment::Dumbbells, Equipment::Bench], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Advanced,
        default_sets: 4, default_reps: "8-10/leg", form_cue: Some("Brutal but it works"), note: "",
        muscle_target: Some("Quads + glutes, one leg at a time"),
        why: Some("Builds huge legs with light weight because all the load is on one leg. Fixes imbalances."),
        when_to_use: Some("Light DBs work great here. Hard to balance at first, give it 2-3 sessions."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-reverse-lunge", name: "DB Reverse Lunge", muscle: MuscleGroup::Quads,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "10/leg", form_cue: Some("Step back, knee to the floor"), note: "",
        muscle_target: Some("Quads + glutes, one leg, knee-friendly"),
        why: Some("Step backward into a lunge — easier on the knees than forward lunges and simpler to balance than Bulgarians."),
        when_to_use: Some("Knees feel cranky on squats, or you want unilateral work that's easy to learn."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-step-up", name: "DB Step-Up", muscle: MuscleGroup::Quads,
        equipment: &[Equipment::Dumbbells, Equipment::Bench], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "10/leg", form_cue: Some("Step onto the bench"), note: "",
        muscle_target: Some("Quads + glutes, unilateral"),
        why: Some("Step up onto your bench with DBs. Simple, scalable, great for beginners."),
        when_to_use: Some("Beginner-friendly unilateral work. Or as a warm-up."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "leg-extension", name: "Leg Extension", muscle: MuscleGroup::Quads,
        equipment: &[Equipment::Machine], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("MWM-989 leg developer"), note: "",
        muscle_target: Some("Quads only (pure isolation)"),
        why: Some("MWM-989 leg developer. Hits quads without any glute, back, or balance involvement."),
        when_to_use: Some("After squats to fully fatigue the quads. Or when you don't want to load your spine."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-inner-thigh", name: "Inner Thigh Leg Cross", muscle: MuscleGroup::Quads,
        equipment: &[Equipment::Machine], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("Squeeze the legs together"), note: "",
        muscle_target: Some("Inner thigh (adductors)"),
        why: Some("MWM-989 hip station. Squeeze the legs together against resistance — trains the inner-thigh adductors most leg work misses."),
        when_to_use: Some("Round out leg day with inner-thigh work."),
        fallback_only: false, pick_bias: 0.35, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-romanian-deadlift", name: "DB Romanian Deadlift", muscle: MuscleGroup::Hamstrings,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Intermediate,
        default_sets: 4, default_reps: "8-10", form_cue: Some("Posture work too"), note: "",
        muscle_target: Some("Hamstrings + glutes + spinal erectors (low back)"),
        why: Some("Best all-around posterior chain builder. Also fixes posture and builds the \"athletic back\" look."),
        when_to_use: Some("Default pick. Do these."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-stiff-leg-deadlift", name: "DB Stiff-Leg Deadlift", muscle: MuscleGroup::Hamstrings,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Intermediate,
        default_sets: 3, default_reps: "10-12", form_cue: Some("Hamstring stretch"), note: "",
        muscle_target: Some("Hamstrings (max stretch)"),
        why: Some("Almost-straight legs put more stretch on the hamstrings, which is what builds size."),
        when_to_use: Some("Variation on RDLs. More hamstring, less glute and back."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "leg-curl", name: "Leg Curl", muscle: MuscleGroup::Hamstrings,
        equipment: &[Equipment::Machine], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("MWM-989 leg developer"), note: "",
        muscle_target: Some("Hamstrings only"),
        why: Some("MWM-989 leg developer. Pure hamstring isolation — no spinal load, no balance."),
        when_to_use: Some("Low back is tired or sore. Or to finish hamstrings after RDLs."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-single-leg-rdl", name: "Single-Leg DB RDL", muscle: MuscleGroup::Hamstrings,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Advanced,
        default_sets: 3, default_reps: "10/leg", form_cue: Some("Hinge on one leg, balance"), note: "",
        muscle_target: Some("Hamstrings + glutes, one leg + balance"),
        why: Some("Hold one DB, hinge on one leg while the other extends straight back. Builds insane balance."),
        when_to_use: Some("You've mastered regular RDLs and want a new challenge."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-walking-lunge", name: "DB Walking Lunge", muscle: MuscleGroup::Glutes,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Compound, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "10/leg", form_cue: Some("Unilateral balance"), note: "",
        muscle_target: Some("Glutes + quads, moving"),
        why: Some("The walking pattern recruits glutes more than stationary leg exercises."),
        when_to_use: Some("Default pick. Easy to learn, hits glutes well."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "db-glute-bridge", name: "DB Glute Bridge", muscle: MuscleGroup::Glutes,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("On the floor, DB on hips"), note: "",
        muscle_target: Some("Glutes + hamstrings"),
        why: Some("Lie on floor, DB on hips, drive hips up. Easy on the back, hits glutes and hamstrings together."),
        when_to_use: Some("Low back is sore. Or as a finisher."),
        fallback_only: false, pick_bias: 0.7, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-leg-kickback", name: "Leg Kickback", muscle: MuscleGroup::Glutes,
        equipment: &[Equipment::Machine], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("Kick one leg straight back"), note: "",
        muscle_target: Some("Glutes only (isolation)"),
        why: Some("MWM-989 hip station. Kick one leg straight back against resistance — pure glute isolation."),
        when_to_use: Some("Default machine glute exercise."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-outer-leg-kick", name: "Outer Leg Kick", muscle: MuscleGroup::Glutes,
        equipment: &[Equipment::Machine], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("Push the leg out to the side"), note: "",
        muscle_target: Some("Glutes + hip abductors (side of the hip)"),
        why: Some("MWM-989 hip station. Push the leg out to the side against resistance — hits the glute medius on the side of the hip."),
        when_to_use: Some("Hip/glute shaping alongside kickbacks."),
        fallback_only: false, pick_bias: 0.5, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "standing-calf-raise", name: "Standing Calf Raise", muscle: MuscleGroup::Calves,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 4, default_reps: "12-15", form_cue: Some("DB in hand"), note: "",
        muscle_target: Some("Upper calf (gastrocnemius, the diamond shape)"),
        why: Some("Standing position with straight legs targets the bigger, more visible part of the calf."),
        when_to_use: Some("Default pick."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "seated-calf-raise", name: "Seated Calf Raise", muscle: MuscleGroup::Calves,
        equipment: &[Equipment::Dumbbells], unit: ExerciseUnit::Dumbbell,
        tags: &[ExerciseTag::Isolation, ExerciseTag::FreeWeight], difficulty: Difficulty::Beginner,
        default_sets: 4, default_reps: "12-15", form_cue: Some("Different head"), note: "",
        muscle_target: Some("Lower calf (soleus, the flat muscle underneath)"),
        why: Some("Bent-knee position targets a DIFFERENT calf muscle than standing raises."),
        when_to_use: Some("Train both standing and seated for full calf development."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "single-leg-calf-raise", name: "Single-Leg Calf Raise", muscle: MuscleGroup::Calves,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Bodyweight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "15-20", form_cue: Some("Bodyweight, one leg at a time"), note: "",
        muscle_target: Some("One calf at a time"),
        why: Some("No equipment needed. Bodyweight is plenty for calves."),
        when_to_use: Some("No equipment, or to fix imbalance between calves."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "plank", name: "Plank", muscle: MuscleGroup::Core,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Bodyweight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "30-60s", form_cue: Some("Brace hard, flat back"), note: "",
        muscle_target: Some("Whole core, isometric"),
        why: Some("Builds the bracing strength that protects your back during squats and deadlifts."),
        when_to_use: Some("No pull-up bar, or as a warm-up to other core work."),
        fallback_only: false, pick_bias: 0.7, timed: true, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-high-pulley-crunch", name: "High Pulley Ab Crunch", muscle: MuscleGroup::Core,
        equipment: &[Equipment::Cable], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "10-15", form_cue: Some("Kneel and crunch down"), note: "",
        muscle_target: Some("Upper abs (six-pack), loadable"),
        why: Some("MWM-989 high pulley — kneel facing the machine and crunch down. Lets you ADD WEIGHT to ab work for real progression."),
        when_to_use: Some("You want six-pack development with actual weight progression."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "mwm-oblique-side-bend", name: "Oblique Side Bend", muscle: MuscleGroup::Core,
        equipment: &[Equipment::Cable], unit: ExerciseUnit::Plates,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Machine], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("Bend to the side, one side at a time"), note: "",
        muscle_target: Some("Obliques (the sides of your waist)"),
        why: Some("MWM-989 low pulley with a handle. Bend to the side against resistance — trains the obliques along the sides of your waist."),
        when_to_use: Some("Add side-ab work for a complete core."),
        fallback_only: false, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "lying-leg-raise", name: "Lying Leg Raise", muscle: MuscleGroup::Core,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Bodyweight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("Lower slowly, don't arch"), note: "",
        muscle_target: Some("Lower abs"),
        why: Some("Lie on the floor, raise straight legs to vertical, lower slowly without touching the ground."),
        when_to_use: Some("No pull-up bar available."),
        fallback_only: false, pick_bias: 0.7, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "bw-inverted-row", name: "Inverted Row", muscle: MuscleGroup::Back,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Compound, ExerciseTag::Bodyweight], difficulty: Difficulty::Intermediate,
        default_sets: 4, default_reps: "AMRAP", form_cue: Some("Under a sturdy table, body straight"), note: "",
        muscle_target: Some("Whole back + biceps"),
        why: Some("Lie under a sturdy table (or low bar), grip the edge, pull your chest up keeping the body straight. The best equipment-free horizontal pull."),
        when_to_use: Some("Bodyweight only. Your main back builder when you have no bar or machine."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "bw-superman", name: "Superman", muscle: MuscleGroup::Back,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Bodyweight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15", form_cue: Some("Lift chest + legs off the floor"), note: "",
        muscle_target: Some("Lower/mid back + erectors"),
        why: Some("Lie face-down, lift your chest and legs off the floor and squeeze. Hits the back chain with zero equipment."),
        when_to_use: Some("Bodyweight back work alongside inverted rows."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "bw-pike-push-up", name: "Pike Push-Up", muscle: MuscleGroup::Shoulders,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Compound, ExerciseTag::Bodyweight], difficulty: Difficulty::Intermediate,
        default_sets: 3, default_reps: "AMRAP", form_cue: Some("Hips high, press head toward floor"), note: "",
        muscle_target: Some("Front + side delts"),
        why: Some("Hips up in an inverted-V, press your head toward the floor — a bodyweight overhead press for the shoulders."),
        when_to_use: Some("Bodyweight only. Your pressing shoulder builder."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "bw-prone-reverse-fly", name: "Prone Reverse Fly", muscle: MuscleGroup::RearDelts,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Bodyweight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "15-20", form_cue: Some("Face-down, raise arms like wings"), note: "",
        muscle_target: Some("Rear delts + upper back"),
        why: Some("Lie face-down, raise straight arms out to the sides like wings and squeeze. Bodyweight rear-delt and posture work."),
        when_to_use: Some("Bodyweight only, or as posture work anywhere."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "bw-doorframe-curl", name: "Doorframe Curl", muscle: MuscleGroup::Biceps,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Bodyweight], difficulty: Difficulty::Intermediate,
        default_sets: 3, default_reps: "10-15", form_cue: Some("Lean back, curl your bodyweight up"), note: "",
        muscle_target: Some("Biceps"),
        why: Some("Grip a sturdy doorframe edge (or towel around a post), lean back and curl your bodyweight up. The only real equipment-free biceps move."),
        when_to_use: Some("Bodyweight only. Use it when you have no dumbbells or bar."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "bw-squat", name: "Bodyweight Squat", muscle: MuscleGroup::Quads,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Compound, ExerciseTag::Bodyweight], difficulty: Difficulty::Beginner,
        default_sets: 4, default_reps: "15-20", form_cue: Some("Full depth, controlled"), note: "",
        muscle_target: Some("Quads + glutes"),
        why: Some("The foundation lower-body movement. Sit back to full depth and drive up. Add a pause or slow tempo to make it harder."),
        when_to_use: Some("Bodyweight only. Your main squat pattern."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "bw-reverse-lunge", name: "Bodyweight Reverse Lunge", muscle: MuscleGroup::Quads,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Compound, ExerciseTag::Bodyweight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12/leg", form_cue: Some("Step back, knee toward floor"), note: "",
        muscle_target: Some("Quads + glutes, one leg"),
        why: Some("Step backward into a lunge — knee-friendly unilateral leg work with no equipment."),
        when_to_use: Some("Bodyweight only, or to add single-leg work."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "bw-good-morning", name: "Bodyweight Good Morning", muscle: MuscleGroup::Hamstrings,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Compound, ExerciseTag::Bodyweight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "15-20", form_cue: Some("Hands behind head, hinge at the hips"), note: "",
        muscle_target: Some("Hamstrings + glutes + lower back"),
        why: Some("Hands behind your head, soft knees, hinge forward at the hips and feel the hamstrings stretch, then stand tall. A bodyweight posterior-chain hinge."),
        when_to_use: Some("Bodyweight only. Your hamstring hinge."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "bw-sliding-leg-curl", name: "Sliding Leg Curl", muscle: MuscleGroup::Hamstrings,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Bodyweight], difficulty: Difficulty::Intermediate,
        default_sets: 3, default_reps: "10-15", form_cue: Some("Heels on a towel, slide out and curl back"), note: "",
        muscle_target: Some("Hamstrings"),
        why: Some("Bridge up with your heels on a towel/socks on a smooth floor, slide your feet out, then curl them back in. Bodyweight hamstring isolation."),
        when_to_use: Some("Bodyweight only, or to finish hamstrings."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
    ExerciseDef {
        id: "bw-single-leg-glute-bridge", name: "Single-Leg Glute Bridge", muscle: MuscleGroup::Glutes,
        equipment: &[Equipment::BodyweightOnly], unit: ExerciseUnit::Bodyweight,
        tags: &[ExerciseTag::Isolation, ExerciseTag::Bodyweight], difficulty: Difficulty::Beginner,
        default_sets: 3, default_reps: "12-15/leg", form_cue: Some("One foot down, drive hips up"), note: "",
        muscle_target: Some("Glutes + hamstrings, one side"),
        why: Some("Lie on your back, one foot planted, drive your hips up on a single leg. Loads the glute hard with just bodyweight."),
        when_to_use: Some("Bodyweight only. Your glute builder."),
        fallback_only: true, pick_bias: 1.0, timed: false, fixed_reps: false,
    },
];

// ── Names for history (review decision 3) ──
//
// Old history can name movements outside the 58-movement pool: any of the Kotlin library's 116
// definitions, or the seed split's slot ids (`ua1`..`lb6`) logged before a regenerate. These two
// tables carry only what the import needs of them, the display name and the unit code, copied from
// `ExerciseLibrary.kt` (every `ExerciseDef`, comments stripped) and `Program.kt` (`defaultDays`,
// first definition of each id) by a script. Nothing else reads them: they are names, not movements.

/// `(id, display name, unit code)` for every `ExerciseDef` in Kotlin's `ExerciseLibrary.kt`.
pub static KOTLIN_NAMES: &[(&str, &str, &str)] = &[
    ("db-bench-press", "DB Bench Press", "db"),
    ("incline-db-bench-press", "Incline DB Bench Press", "db"),
    ("mwm-seated-bench-press", "Seated Bench Press", "plates"),
    ("db-fly", "DB Fly", "db"),
    ("push-up", "Push-Up", "bw"),
    ("mwm-wide-lat-pulldown", "Wide Lat Pulldown", "plates"),
    ("db-row", "DB Row (1-arm)", "db"),
    ("chest-supported-db-row", "Chest-Supported DB Row", "db"),
    ("pull-up", "Pull-Up", "bw"),
    ("chin-up", "Chin-Up", "bw"),
    ("mwm-close-grip-pulldown", "Close-Grip Lat Pulldown", "plates"),
    ("mwm-straight-arm-pulldown", "Straight-Arm Pulldown", "plates"),
    ("db-pullover", "DB Pullover", "db"),
    ("db-lateral-raise", "DB Lateral Raise", "db"),
    ("mwm-upright-row", "Upright Row", "plates"),
    ("db-overhead-press", "DB Overhead Press", "db"),
    ("db-front-raise", "DB Front Raise", "db"),
    ("mwm-front-delt-raise", "Front Delt Raise", "plates"),
    ("db-rear-delt-fly", "Rear Delt DB Fly", "db"),
    ("db-hammer-curl", "DB Hammer Curl", "db"),
    ("db-curl", "DB Curl", "db"),
    ("db-incline-curl", "DB Incline Curl", "db"),
    ("mwm-seated-bicep-curl", "Seated Bicep Curl", "plates"),
    ("db-concentration-curl", "DB Concentration Curl", "db"),
    ("mwm-standing-bicep-curl", "Standing Bicep Curl", "plates"),
    ("db-overhead-tricep-ext", "DB Overhead Tricep Ext.", "db"),
    ("db-skull-crusher", "DB Skull Crusher", "db"),
    ("mwm-tricep-pushdown", "Tricep Pushdown", "plates"),
    ("close-grip-db-press", "Close-Grip DB Press", "db"),
    ("bench-dip", "Bench Dip", "bw"),
    ("diamond-push-up", "Diamond Push-Up", "bw"),
    ("goblet-squat", "Goblet Squat", "db"),
    ("db-squat", "DB Squat", "db"),
    ("db-bulgarian-split-squat", "DB Bulgarian Split Squat", "db"),
    ("db-reverse-lunge", "DB Reverse Lunge", "db"),
    ("db-step-up", "DB Step-Up", "db"),
    ("leg-extension", "Leg Extension", "plates"),
    ("mwm-inner-thigh", "Inner Thigh Leg Cross", "plates"),
    ("db-romanian-deadlift", "DB Romanian Deadlift", "db"),
    ("db-stiff-leg-deadlift", "DB Stiff-Leg Deadlift", "db"),
    ("leg-curl", "Leg Curl", "plates"),
    ("db-single-leg-rdl", "Single-Leg DB RDL", "db"),
    ("db-walking-lunge", "DB Walking Lunge", "db"),
    ("db-glute-bridge", "DB Glute Bridge", "db"),
    ("mwm-leg-kickback", "Leg Kickback", "plates"),
    ("mwm-outer-leg-kick", "Outer Leg Kick", "plates"),
    ("standing-calf-raise", "Standing Calf Raise", "db"),
    ("seated-calf-raise", "Seated Calf Raise", "db"),
    ("single-leg-calf-raise", "Single-Leg Calf Raise", "bw"),
    ("hanging-knee-raise", "Hanging Knee Raise", "bw"),
    ("plank", "Plank", "bw"),
    ("mwm-high-pulley-crunch", "High Pulley Ab Crunch", "plates"),
    ("mwm-oblique-side-bend", "Oblique Side Bend", "plates"),
    ("lying-leg-raise", "Lying Leg Raise", "bw"),
    ("dead-hang", "Dead Hang", "bw"),
    ("wall-sit", "Wall Sit", "bw"),
    ("side-plank", "Side Plank", "bw"),
    ("bw-inverted-row", "Inverted Row", "bw"),
    ("bw-superman", "Superman", "bw"),
    ("bw-pike-push-up", "Pike Push-Up", "bw"),
    ("bw-prone-reverse-fly", "Prone Reverse Fly", "bw"),
    ("bw-doorframe-curl", "Doorframe Curl", "bw"),
    ("bw-squat", "Bodyweight Squat", "bw"),
    ("bw-reverse-lunge", "Bodyweight Reverse Lunge", "bw"),
    ("bw-good-morning", "Bodyweight Good Morning", "bw"),
    ("bw-sliding-leg-curl", "Sliding Leg Curl", "bw"),
    ("bw-single-leg-glute-bridge", "Single-Leg Glute Bridge", "bw"),
    ("barbell-bench-press", "Barbell Bench Press", "wt"),
    ("incline-barbell-bench", "Incline Barbell Bench", "wt"),
    ("machine-chest-press", "Machine Chest Press", "wt"),
    ("pec-deck", "Pec Deck", "wt"),
    ("cable-fly", "Cable Fly", "wt"),
    ("smith-bench-press", "Smith Bench Press", "wt"),
    ("dip", "Dip", "bw"),
    ("barbell-row", "Barbell Row", "wt"),
    ("lat-pulldown", "Lat Pulldown", "wt"),
    ("seated-cable-row", "Seated Cable Row", "wt"),
    ("suspension-row", "Suspension Row", "bw"),
    ("band-row", "Band Row", "bw"),
    ("barbell-overhead-press", "Barbell Overhead Press", "wt"),
    ("machine-shoulder-press", "Machine Shoulder Press", "wt"),
    ("cable-lateral-raise", "Cable Lateral Raise", "wt"),
    ("smith-shoulder-press", "Smith Shoulder Press", "wt"),
    ("kb-press", "KB Overhead Press", "wt"),
    ("band-lateral-raise", "Band Lateral Raise", "bw"),
    ("face-pull", "Face Pull", "wt"),
    ("reverse-pec-deck", "Reverse Pec Deck", "wt"),
    ("band-pull-apart", "Band Pull-Apart", "bw"),
    ("suspension-face-pull", "Suspension Face Pull", "bw"),
    ("barbell-curl", "Barbell Curl", "wt"),
    ("ez-bar-curl", "EZ-Bar Curl", "wt"),
    ("cable-curl", "Cable Curl", "wt"),
    ("preacher-curl", "Preacher Curl", "wt"),
    ("close-grip-bench-press", "Close-Grip Bench Press", "wt"),
    ("cable-tricep-pushdown", "Cable Tricep Pushdown", "wt"),
    ("ez-bar-skullcrusher", "EZ-Bar Skullcrusher", "wt"),
    ("dip-machine", "Triceps Dip (machine)", "wt"),
    ("back-squat", "Back Squat", "wt"),
    ("front-squat", "Front Squat", "wt"),
    ("leg-press", "Leg Press", "wt"),
    ("hack-squat", "Hack Squat", "wt"),
    ("smith-squat", "Smith Squat", "wt"),
    ("kb-goblet-squat", "KB Goblet Squat", "wt"),
    ("pause-squat", "Pause Squat", "wt"),
    ("trap-bar-deadlift", "Trap-Bar Deadlift", "wt"),
    ("barbell-rdl", "Barbell RDL", "wt"),
    ("conventional-deadlift", "Conventional Deadlift", "wt"),
    ("lying-leg-curl", "Lying Leg Curl", "wt"),
    ("seated-leg-curl", "Seated Leg Curl", "wt"),
    ("barbell-hip-thrust", "Barbell Hip Thrust", "wt"),
    ("cable-glute-kickback", "Cable Glute Kickback", "wt"),
    ("kb-swing", "KB Swing", "wt"),
    ("calf-raise-machine", "Calf Raise (machine)", "wt"),
    ("cable-crunch", "Cable Crunch", "wt"),
    ("ab-wheel-rollout", "Ab Wheel Rollout", "bw"),
    ("captains-chair-knee-raise", "Captain's Chair Knee Raise", "bw"),
];
/// `(id, display name, unit code)` for the seed split's slots (Kotlin `Program.defaultDays`).
pub static SEED_NAMES: &[(&str, &str, &str)] = &[
    ("ua1", "DB Bench Press", "db"),
    ("ua2", "Seated Bench Press", "plates"),
    ("ua3", "Wide Lat Pulldown", "plates"),
    ("ua4", "DB Lateral Raise", "db"),
    ("ua5", "DB Overhead Tricep Ext.", "db"),
    ("ua6", "DB Hammer Curl", "db"),
    ("la1", "Goblet Squat", "db"),
    ("la2", "DB Romanian Deadlift", "db"),
    ("la3", "Leg Extension", "plates"),
    ("la4", "DB Walking Lunge", "db"),
    ("la5", "Standing Calf Raise", "db"),
    ("la6", "Hanging Knee Raise", "bw"),
    ("ub1", "DB Row (1-arm)", "db"),
    ("ub2", "Incline DB Bench Press", "db"),
    ("ub3", "Chest-Supported DB Row", "db"),
    ("ub4", "DB Lateral Raise", "db"),
    ("ub5", "DB Skull Crusher", "db"),
    ("ub6", "DB Incline Curl", "db"),
    ("ub7", "Rear Delt DB Fly", "db"),
    ("lb1", "DB Bulgarian Split Squat", "db"),
    ("lb2", "DB Stiff-Leg Deadlift", "db"),
    ("lb3", "Leg Curl", "plates"),
    ("lb4", "Goblet Squat", "db"),
    ("lb5", "Seated Calf Raise", "db"),
    ("lb6", "High Pulley Ab Crunch", "plates"),
];

fn legacy(id: &str) -> Option<&'static (&'static str, &'static str, &'static str)> {
    KOTLIN_NAMES.iter().chain(SEED_NAMES).find(|e| e.0 == id)
}

/// The name Kotlin's `Program.exerciseDisplayName` gives an id without a swap: the pool, the whole
/// Kotlin library, the seed split; `None` when none of them knows it.
pub fn display_name(id: &str) -> Option<&'static str> {
    by_id(id).map(|d| d.name).or_else(|| legacy(id).map(|e| e.1))
}

/// The unit an id was logged in when the row does not say: the pool, then the names tables.
pub fn unit_of(id: &str) -> Option<ExerciseUnit> {
    by_id(id).map(|d| d.unit).or_else(|| legacy(id).and_then(|e| ExerciseUnit::from_code(e.2)))
}

/// Kotlin's `humanizeExerciseId`, the last resort for an id nothing knows ("cable-crunch" →
/// "Cable Crunch").
pub fn humanize_id(id: &str) -> String {
    let id = id.trim();
    let id = id.strip_prefix("ex-").unwrap_or(id);
    let words: Vec<String> = id.split(['-', '_', ' ']).filter(|w| !w.trim().is_empty()).map(|w| {
        let mut c = w.chars();
        c.next().map(|f| f.to_uppercase().chain(c).collect()).unwrap_or_default()
    }).collect();
    if words.is_empty() { "Exercise".into() } else { words.join(" ") }
}

// Ported from program/ExerciseLibraryTest.kt and program/FrozenPresetTest.kt (the tests that read
// only the library; the generator's and the general equipment filter's are not ported), plus the
// pool's own checks.
#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::HashSet;

    #[test]
    fn pool_is_the_58_frozen_ids() {
        // 58: the string literals in ExerciseLibrary.DEVELOPER_FROZEN_IDS (ExerciseLibrary.kt,
        // `val DEVELOPER_FROZEN_IDS`), counted with comment lines left out.
        assert_eq!(DEVELOPER_FROZEN_IDS.len(), 58);
        assert_eq!(POOL.len(), 58);
        let frozen: HashSet<_> = DEVELOPER_FROZEN_IDS.iter().copied().collect();
        let pool: HashSet<_> = POOL.iter().map(|d| d.id).collect();
        assert_eq!(frozen, pool);
    }

    #[test]
    fn ids_and_names_are_unique() {
        let ids: HashSet<_> = POOL.iter().map(|d| d.id).collect();
        let names: HashSet<_> = POOL.iter().map(|d| d.name).collect();
        assert_eq!(ids.len(), POOL.len());
        assert_eq!(names.len(), POOL.len());
        let frozen: HashSet<_> = DEVELOPER_FROZEN_IDS.iter().collect();
        assert_eq!(frozen.len(), 58);
    }

    #[test]
    fn maps_name_only_pool_ids() {
        for (id, _) in PATTERNS { assert!(by_id(id).is_some(), "{id}"); }
        for (id, _) in CONTRAINDICATIONS { assert!(by_id(id).is_some(), "{id}"); }
    }

    #[test]
    fn enums_serialize_as_kotlin_constant_names() {
        let s = |v: serde_json::Value| v.as_str().unwrap().to_string();
        assert_eq!(s(serde_json::to_value(MuscleGroup::RearDelts).unwrap()), "REAR_DELTS");
        assert_eq!(s(serde_json::to_value(Equipment::BodyweightOnly).unwrap()), "BODYWEIGHT_ONLY");
        assert_eq!(s(serde_json::to_value(Equipment::EzBar).unwrap()), "EZ_BAR");
        assert_eq!(s(serde_json::to_value(ExerciseUnit::Plates).unwrap()), "PLATES");
        assert_eq!(s(serde_json::to_value(ExerciseTag::FreeWeight).unwrap()), "FREE_WEIGHT");
        assert_eq!(s(serde_json::to_value(MovementPattern::TricepExtension).unwrap()), "TRICEP_EXTENSION");
        assert_eq!(s(serde_json::to_value(ProblemArea::LowerBack).unwrap()), "LOWER_BACK");
        assert_eq!(serde_json::from_str::<Difficulty>("\"ADVANCED\"").unwrap(), Difficulty::Advanced);
        assert_eq!(MuscleGroup::from_code("rear-delts"), Some(MuscleGroup::RearDelts));
        assert_eq!(ExerciseUnit::from_code("db"), Some(ExerciseUnit::Dumbbell));
    }

    #[test]
    fn spot_checks_against_the_kotlin() {
        let d = by_id("db-lateral-raise").unwrap();
        assert_eq!((d.default_sets, d.default_reps, d.pick_bias), (4, "12-15", 1.5));
        assert_eq!(d.pattern(), MovementPattern::LateralRaise);
        let p = by_id("plank").unwrap();
        assert!(p.timed);
        assert_eq!(p.pattern(), MovementPattern::Core);
        assert_eq!(p.contraindications(), &[ProblemArea::Wrists]);
        assert!(by_id("push-up").unwrap().fallback_only);
        assert!(by_id("mwm-wide-lat-pulldown").unwrap().curated_only());
        assert_eq!(pattern_of("bw-superman"), MovementPattern::Isolation);
        assert!(MovementPattern::Fly.is_isolation() && !MovementPattern::Core.is_isolation());
    }

    /// New in Avex RS: the lower-back lifts are the ones whose own words say so, a beginner is
    /// handed each of them, and there is one that needs the dumbbells and two that need nothing.
    #[test]
    fn the_lower_back_lifts_are_the_ones_whose_target_names_it() {
        for d in POOL {
            let says = d.muscle_target.is_some_and(|t| { let t = t.to_lowercase(); t.contains("low back") || t.contains("lower back") || t.contains("lower/mid back") });
            assert_eq!(trains_lower_back(d.id), says, "{}", d.id);
        }
        for id in LOWER_BACK_IDS {
            let d = by_id(id).unwrap();
            assert!(d.difficulty != Difficulty::Advanced && is_available(d, &MWM_GEAR), "{id}");
        }
        assert_eq!(LOWER_BACK_IDS.iter().filter(|id| by_id(id).unwrap().fallback_only).count(), 2);
        assert_eq!(pattern_of("db-romanian-deadlift"), MovementPattern::Hinge);
    }

    // ── ExerciseLibraryTest ──

    #[test]
    fn swap_candidates_excludes_disliked() {
        assert!(swap_candidates(MuscleGroup::Chest, &["db-bench-press"]).all(|d| d.id != "db-bench-press"));
    }

    #[test]
    fn mwm989_combo_covers_every_muscle() {
        for m in MuscleGroup::ALL {
            assert!(swap_candidates(m, &[]).next().is_some(), "{m:?} has no exercise in the pool");
        }
    }

    #[test]
    fn every_compound_carries_a_movement_pattern() {
        let missing: Vec<_> = POOL.iter()
            .filter(|d| d.has_tag(ExerciseTag::Compound) && d.pattern() == MovementPattern::Isolation)
            .map(|d| d.id).collect();
        assert!(missing.is_empty(), "compounds without a movement pattern: {missing:?}");
    }

    #[test]
    fn every_isolation_in_a_multi_slot_muscle_belongs_to_a_family() {
        let allowed = ["mwm-inner-thigh", "mwm-outer-leg-kick", "wall-sit", "dead-hang", "bw-superman", "side-plank"];
        let generic: Vec<_> = POOL.iter()
            .filter(|d| d.has_tag(ExerciseTag::Isolation) && d.pattern() == MovementPattern::Isolation)
            .map(|d| d.id).filter(|id| !allowed.contains(id)).collect();
        assert!(generic.is_empty(), "isolations with no family: {generic:?}");
    }

    // ── FrozenPresetTest ──

    #[test]
    fn every_frozen_id_resolves_to_a_real_movement() {
        let missing: Vec<_> = DEVELOPER_FROZEN_IDS.iter().filter(|id| by_id(id).is_none()).collect();
        assert!(missing.is_empty(), "{missing:?}");
    }

    #[test]
    fn frozen_pool_has_no_incline_or_pull_up_bar_movements() {
        let offenders: Vec<_> = POOL.iter()
            .filter(|d| d.equipment.contains(&Equipment::InclineBench) || d.equipment.contains(&Equipment::PullUpBar))
            .map(|d| d.id).collect();
        assert!(offenders.is_empty(), "{offenders:?}");
    }

    #[test]
    fn every_frozen_movement_is_doable_on_his_gear() {
        let undoable: Vec<_> = POOL.iter().filter(|d| !is_available(d, &MWM_GEAR)).map(|d| d.id).collect();
        assert!(undoable.is_empty(), "{undoable:?}");
    }

    #[test]
    fn swap_candidates_with_freeze_stay_inside_the_pool() {
        for m in MuscleGroup::ALL {
            assert!(swap_candidates(m, &[]).all(|d| DEVELOPER_FROZEN_IDS.contains(&d.id) || EXTRA.iter().any(|x| x.id == d.id)));
        }
    }

    #[test]
    fn the_names_table_covers_every_kotlin_definition() {
        // Every `ExerciseDef("<id>"` in ExerciseLibrary.kt, block and line comments stripped: 116.
        let kt = include_str!("../../../apps/avex/forge-android/app/src/main/java/com/forge/app/program/ExerciseLibrary.kt");
        let mut text = String::new();
        let mut rest = kt;
        while let Some(i) = rest.find("/*") {
            text.push_str(&rest[..i]);
            rest = rest[i..].find("*/").map_or("", |j| &rest[i + j + 2..]);
        }
        text.push_str(rest);
        let ids: Vec<&str> = text.lines().filter(|l| !l.trim_start().starts_with("//"))
            .filter_map(|l| l.split_once("ExerciseDef(\"")).map(|(_, r)| r.split('"').next().unwrap()).collect();
        assert_eq!(ids.len(), 116);
        assert_eq!(KOTLIN_NAMES.len(), 116);
        let table: HashSet<_> = KOTLIN_NAMES.iter().map(|e| e.0).collect();
        assert_eq!(table, ids.iter().copied().collect::<HashSet<_>>());
        for d in POOL {
            assert_eq!(display_name(d.id), Some(d.name), "{}", d.id);
            assert!(table.contains(d.id), "{}", d.id);
        }
        for e in KOTLIN_NAMES.iter().chain(SEED_NAMES) { assert!(ExerciseUnit::from_code(e.2).is_some(), "{}", e.0); }
        assert_eq!(SEED_NAMES.len(), 25);
        assert_eq!(display_name("ua1"), Some("DB Bench Press"));
        assert_eq!(unit_of("ua2"), Some(ExerciseUnit::Plates));
        assert_eq!(display_name("nope"), None);
        assert_eq!(humanize_id("ex-cable_crunch"), "Cable Crunch");
        assert_eq!(humanize_id(" "), "Exercise");
    }
}

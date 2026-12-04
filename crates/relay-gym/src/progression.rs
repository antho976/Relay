//! The coach's set-by-set rules, ported as they are from the Kotlin app (Avex RS stage 3):
//! `domain/adapt/ProgressionAdvisor.kt` (double progression, the back-off, the plateau ladder),
//! `EffortModel.kt` (how hard was that), the progression part of `AdaptThresholds.kt`,
//! `RepRange` (in ProgressionAdvisor.kt), `BlockPhase.composedLoadScale` (`coach/BlockPlanner.kt`)
//! and the easing after a break (`coach/LifeEvents.kt`: the layoff ramp and a stale lift).
//!
//! This is Kotlin's arithmetic on a load that moves freely: a 2.5 lb (or 2.5 kg, or half stone)
//! grid, the plate machine one plate at a time. The owner's gear (two dumbbell pairs, a stack of
//! known height) is applied on top of it by [`crate::coach`], which is new; nothing here knows
//! the gear. Parity with the Kotlin is held by `progression/parity.rs`.
//!
//! Pure and deterministic: no clock, no store.

use crate::e1rm::{epley, LiftSet};
use crate::library::ExerciseUnit;
use std::collections::{HashMap, HashSet};

// ── AdaptThresholds (the progression part) ───────────────────────────────────

/// Kotlin `AdaptThresholds`, with Kotlin's names and defaults: the fields System 1 (progression),
/// System 5 (deload), the weekly pass and System 6 (readiness) read. Rest tuning, insights and
/// ordering are not here (rest tuning is `crate::rest`'s own struct).
#[derive(Debug, Clone, PartialEq)]
pub struct AdaptThresholds {
    /// Smallest dumbbell increment and the grid suggestions snap to, for lb users.
    pub dumbbell_step_lb: f64,
    /// The same step for kg users, in kg.
    pub load_step_kg: f64,
    /// The same step for stones users, in stones.
    pub load_step_st: f64,
    /// Per-set RPE at or below this counts as room to progress.
    pub rpe_easy_max: f64,
    /// Per-set RPE at or above this is brutal: back off.
    pub rpe_brutal_min: f64,
    /// Per-set RPE at or above this reads as a near-maximal bout (the stall signature).
    pub rpe_high_effort_min: f64,
    /// Multipliers for the session's LIGHT and HARD intensity picks.
    pub intensity_light_scale: f64,
    pub intensity_hard_scale: f64,
    /// An e1RM must beat the prior best by this fraction to count as improvement.
    pub stall_tolerance: f64,
    /// Bouts with no e1RM improvement before anything fires.
    pub plateau_min_bouts: usize,
    /// Stall length at which the call becomes a rep-range change.
    pub rep_shift_after_stalled_bouts: usize,
    /// Stall length at which the call becomes a variation swap.
    pub swap_after_stalled_bouts: usize,
    /// Stall length at which plateau calls are HIGH confidence.
    pub high_confidence_stall: usize,
    /// Weight reset for a high-effort stall.
    pub reset_fraction: f64,
    /// High-effort bouts in the recent window for a stall to read as high effort.
    pub high_effort_count_in_window: usize,
    /// Max variation candidates on a swap.
    pub swap_candidate_count: usize,
    /// Readiness is bounded to ± this percent (`readinessMaxPercent`).
    pub readiness_max_percent: i32,

    // ── Deload (System 5), the weekly pass, readiness (System 6): `crate::week` reads these ──
    /// The fatigue window, in days.
    pub deload_window_days: i64,
    /// Finished sessions (and one full window of history) before any deload call.
    pub deload_min_sessions: usize,
    /// Fatigue score at which the deload fires, and at which it reads HIGH confidence.
    pub deload_score_threshold: i32,
    pub deload_high_score: i32,
    /// A deload inside the last N days mutes the advisor.
    pub deload_recent_deload_suppress_days: i64,
    /// Effort inflation: hard/brutal share of rated bouts (with a minimum count) at flat volume.
    pub deload_effort_share: f64,
    pub deload_min_rated_bouts: usize,
    /// Rep drop-off from the first to the last set, with a minimum of bouts.
    pub deload_dropoff_threshold: f64,
    pub deload_min_dropoff_bouts: usize,
    /// The "prior month" before the window (e1RM regression, resting HR, HRV).
    pub deload_prior_baseline_days: i64,
    /// e1RM regression: window best under this fraction of the prior best, on N or more lifts.
    pub deload_regression_fraction: f64,
    pub deload_regression_lifts: usize,
    /// Sleep debt (Health Connect): nights needed, and the average-minutes ceiling.
    pub deload_min_sleep_nights: usize,
    pub deload_sleep_debt_minutes: i32,
    /// Resting HR (Health Connect): samples in each span, and the rise in bpm.
    pub deload_min_resting_hr_samples: usize,
    pub deload_resting_hr_delta_bpm: i32,
    /// Session mood: moods needed, and the drained/off share.
    pub deload_min_moods: usize,
    pub deload_low_mood_share: f64,
    /// HRV (Health Connect): samples in each span, and the drop below the prior average.
    pub deload_min_hrv_samples: usize,
    pub deload_hrv_drop_fraction: f64,
    /// Daily steps (Health Connect): days needed, and the daily average.
    pub deload_min_step_days: usize,
    pub deload_high_daily_steps: i32,
    /// Overdue: no deload in the last N weeks.
    pub deload_no_deload_weeks: i64,
    /// Plateaus: N or more stalled lifts.
    pub deload_plateau_count: usize,
    /// A score this many points under the deload line makes a quiet week a consolidation week.
    pub consolidate_band_points: i32,
    /// The Week Brief's mesocycle line: weeks in a block.
    pub mesocycle_weeks: i64,
    /// The watcher: a rep-range change whose best e1RM ends under this fraction of the prior best failed.
    pub rep_shift_regress_fraction: f64,
    /// Readiness: sessions needed before it speaks.
    pub readiness_min_sessions: usize,
    /// How long a post-session mood speaks for, in hours.
    pub readiness_mood_hours: i64,
    /// Readiness at or below minus this reads as "not a hard session today".
    pub readiness_rest_threshold: i32,
    /// How long this morning's check-in speaks for, in hours.
    pub readiness_checkin_hours: i64,
    /// Percent off while sick, and during the return ramp.
    pub readiness_sick_penalty: i32,
    pub readiness_comeback_penalty: i32,
    /// Measured sleep (Health Connect): short and long nights, in minutes.
    pub readiness_short_sleep_minutes: i32,
    pub readiness_good_sleep_minutes: i32,
    /// Resting HR (Health Connect): baseline samples and the rise that speaks.
    pub readiness_min_resting_hr_samples: usize,
    pub readiness_resting_hr_delta_bpm: i32,
    /// HRV (Health Connect): baseline samples and the drop in percent.
    pub readiness_min_hrv_samples: usize,
    pub readiness_hrv_drop_percent: i32,
    /// Steps yesterday past which the day counts against today (Health Connect).
    pub readiness_high_step_day: i32,
    /// Percent for a drained/off mood, and for a strong one.
    pub readiness_low_mood_penalty: i32,
    pub readiness_strong_mood_bonus: i32,
}

impl Default for AdaptThresholds {
    fn default() -> Self {
        AdaptThresholds {
            dumbbell_step_lb: 2.5, load_step_kg: 2.5, load_step_st: 0.5,
            rpe_easy_max: 8.0, rpe_brutal_min: 9.5, rpe_high_effort_min: 9.0,
            intensity_light_scale: 0.9, intensity_hard_scale: 1.05,
            stall_tolerance: 0.005, plateau_min_bouts: 4, rep_shift_after_stalled_bouts: 6,
            swap_after_stalled_bouts: 8, high_confidence_stall: 6, reset_fraction: 0.10,
            high_effort_count_in_window: 2, swap_candidate_count: 3, readiness_max_percent: 5,
            deload_window_days: 14, deload_min_sessions: 8, deload_score_threshold: 5, deload_high_score: 7,
            deload_recent_deload_suppress_days: 10, deload_effort_share: 0.5, deload_min_rated_bouts: 6,
            deload_dropoff_threshold: 0.30, deload_min_dropoff_bouts: 6, deload_prior_baseline_days: 28,
            deload_regression_fraction: 0.95, deload_regression_lifts: 2, deload_min_sleep_nights: 5,
            deload_sleep_debt_minutes: 390, deload_min_resting_hr_samples: 4, deload_resting_hr_delta_bpm: 5,
            deload_min_moods: 4, deload_low_mood_share: 0.5, deload_min_hrv_samples: 5, deload_hrv_drop_fraction: 0.12,
            deload_min_step_days: 7, deload_high_daily_steps: 14_000, deload_no_deload_weeks: 8, deload_plateau_count: 3,
            consolidate_band_points: 2, mesocycle_weeks: 5, rep_shift_regress_fraction: 0.97,
            readiness_min_sessions: 3, readiness_mood_hours: 48, readiness_rest_threshold: 3, readiness_checkin_hours: 20,
            readiness_sick_penalty: 5, readiness_comeback_penalty: 3, readiness_short_sleep_minutes: 360,
            readiness_good_sleep_minutes: 480, readiness_min_resting_hr_samples: 4, readiness_resting_hr_delta_bpm: 5,
            readiness_min_hrv_samples: 4, readiness_hrv_drop_percent: 12, readiness_high_step_day: 18_000,
            readiness_low_mood_penalty: 2, readiness_strong_mood_bonus: 1,
        }
    }
}

/// Kotlin `WeightUnit`: the unit the owner lifts in.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum WeightUnit { #[default] Lb, Kg, St }

pub const KG_PER_LB: f64 = 0.45359237;
pub const LB_PER_STONE: f64 = 14.0;

/// Kotlin `fromDisplayWeight`.
pub fn from_display_weight(value: f64, unit: WeightUnit) -> f64 {
    match unit { WeightUnit::Kg => value / KG_PER_LB, WeightUnit::St => value * LB_PER_STONE, WeightUnit::Lb => value }
}

impl AdaptThresholds {
    /// Kotlin `loadStepLb`: the step and grid in stored pounds for a lifter in `unit`.
    pub fn load_step_lb(&self, unit: WeightUnit) -> f64 {
        match unit {
            WeightUnit::Lb => self.dumbbell_step_lb,
            WeightUnit::Kg => from_display_weight(self.load_step_kg, WeightUnit::Kg),
            WeightUnit::St => from_display_weight(self.load_step_st, WeightUnit::St),
        }
    }
}

// ── The readings ─────────────────────────────────────────────────────────────

/// Kotlin `EffortRating`: the whole exercise's rating.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum EffortRating { Easy, JustRight, Hard, Brutal }

impl EffortRating {
    pub fn code(self) -> &'static str {
        match self { Self::Easy => "easy", Self::JustRight => "just-right", Self::Hard => "hard", Self::Brutal => "brutal" }
    }
    /// `None` for an unknown code, as Kotlin's `fromCode`.
    pub fn from_code(code: &str) -> Option<Self> {
        [Self::Easy, Self::JustRight, Self::Hard, Self::Brutal].into_iter().find(|e| e.code() == code)
    }
}

/// The fields of Kotlin's `LoggedSet` the progression rules read.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct ProgSet {
    pub weight_lb: Option<f64>,
    pub reps: i32,
    pub rpe: Option<f64>,
    pub assisted: bool,
    pub duration_seconds: Option<i32>,
    pub to_failure: bool,
    /// `warmup`, `drop`, `myo`, `rest_pause`, `negative`, ...; `None` for a plain working set.
    pub set_type: Option<String>,
    /// `easy` / `hard` (Kotlin's per-set difficulty tag); Avex RS's store has none.
    pub difficulty_tag: Option<String>,
}

impl ProgSet {
    pub fn new(weight_lb: Option<f64>, reps: i32) -> Self { ProgSet { weight_lb, reps, ..Default::default() } }
    pub fn lift(&self) -> LiftSet {
        LiftSet { weight_lb: self.weight_lb, reps: self.reps, assisted: self.assisted, duration_seconds: self.duration_seconds }
    }
    pub fn is_working_strength_set(&self) -> bool { self.lift().is_working_strength_set() }
}

/// Kotlin `bestWorkingE1rm` over [`ProgSet`]s.
pub fn best_working_e1rm(sets: &[ProgSet]) -> Option<f64> {
    sets.iter().filter(|s| s.is_working_strength_set()).map(|s| epley(s.weight_lb.unwrap_or_default(), s.reps)).reduce(f64::max)
}

/// Kotlin `EffortModel.SET_TYPE_WARMUP`.
pub const SET_TYPE_WARMUP: &str = "warmup";
const PAST_FAILURE_SET_TYPES: [&str; 4] = ["drop", "myo", "rest_pause", "negative"];

/// Kotlin `EffortModel.Reading`.
#[derive(Debug, Clone, PartialEq)]
pub struct EffortReading {
    pub back_off: bool,
    pub back_off_reason: String,
    pub room_to_progress: bool,
    pub high_effort: bool,
}

/// Kotlin `EffortModel.workingSets`: warm-up rows say nothing about effort.
pub fn effort_working_sets(sets: &[ProgSet]) -> Vec<&ProgSet> {
    sets.iter().filter(|s| s.set_type.as_deref() != Some(SET_TYPE_WARMUP)).collect()
}

/// Kotlin `EffortModel.read`: failure first, then RPE, then the easy/hard tag, then the rating.
pub fn read_effort(sets: &[ProgSet], prev_effort: Option<EffortRating>, t: &AdaptThresholds) -> EffortReading {
    let working = effort_working_sets(sets);
    let max_rpe = working.iter().filter_map(|s| s.rpe).reduce(f64::max);
    let to_failure = working.iter().any(|s| s.to_failure);
    let past = working.iter().any(|s| s.set_type.as_deref().is_some_and(|ty| PAST_FAILURE_SET_TYPES.contains(&ty)));
    let tagged_hard = working.iter().any(|s| s.difficulty_tag.as_deref() == Some("hard"));
    let easy_throughout = !working.is_empty() && working.iter().all(|s| s.difficulty_tag.as_deref() == Some("easy"));
    let (back_off, back_off_reason) = if let Some(r) = max_rpe {
        (r >= t.rpe_brutal_min, format!("last RPE hit {}", kotlin_double(r)))
    } else if to_failure {
        (true, "last set taken to failure".to_string())
    } else if past {
        (true, "last set ran past failure".to_string())
    } else {
        (prev_effort == Some(EffortRating::Brutal), "last rated brutal".to_string())
    };
    let room_to_progress = if to_failure || past {
        false
    } else if let Some(r) = max_rpe {
        r <= t.rpe_easy_max
    } else if tagged_hard {
        false
    } else if easy_throughout {
        true
    } else {
        matches!(prev_effort, None | Some(EffortRating::Easy) | Some(EffortRating::JustRight))
    };
    let high_effort = to_failure || past || max_rpe.is_some_and(|r| r >= t.rpe_high_effort_min)
        || matches!(prev_effort, Some(EffortRating::Hard) | Some(EffortRating::Brutal)) || tagged_hard;
    EffortReading { back_off, back_off_reason, room_to_progress, high_effort }
}

/// Kotlin `RepRange`: a rep range parsed from the plan's text ("8-10", "15", "10/leg").
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct RepRange { pub min: i32, pub max: i32 }

impl RepRange {
    /// Kotlin `RepRange.parse`: the whole string, `^(\d{1,3})(?:\s*-\s*(\d{1,3}))?(?:\s*/\s*[a-z]+)?$`
    /// (case-insensitive), after trimming. Anything else ("AMRAP", "30-60s", "3 x 10") is `None`.
    pub fn parse(text: &str) -> Option<RepRange> {
        let s = text.trim();
        let b = s.as_bytes();
        let mut i = 0;
        let digits = |i: &mut usize| -> Option<i32> {
            let start = *i;
            while *i < b.len() && b[*i].is_ascii_digit() && *i - start < 3 { *i += 1; }
            if *i == start || (*i < b.len() && b[*i].is_ascii_digit()) { return None; }
            s[start..*i].parse().ok()
        };
        let ws = |i: &mut usize| while *i < b.len() && is_regex_space(b[*i]) { *i += 1; };
        let first = digits(&mut i)?;
        let mut second = None;
        let mut j = i;
        ws(&mut j);
        if j < b.len() && b[j] == b'-' {
            j += 1;
            ws(&mut j);
            second = Some(digits(&mut j)?);
            i = j;
        }
        let mut k = i;
        ws(&mut k);
        if k < b.len() && b[k] == b'/' {
            k += 1;
            ws(&mut k);
            let start = k;
            while k < b.len() && b[k].is_ascii_alphabetic() { k += 1; }
            if k == start { return None; }
            i = k;
        }
        if i != b.len() { return None; }
        let second = second.unwrap_or(first);
        Some(RepRange { min: first.min(second), max: first.max(second) })
    }
}

/// Java regex `\s`: space, tab, newline, vertical tab, form feed, carriage return.
fn is_regex_space(c: u8) -> bool { matches!(c, b' ' | b'\t' | b'\n' | 0x0b | 0x0c | b'\r') }

/// Kotlin `PER_SIDE_SUFFIX` (`/\s*[a-z]+$`, case-insensitive): the per-side tail of a rep text.
pub fn per_side_suffix(text: &str) -> &str {
    let s = text.trim();
    let b = s.as_bytes();
    let mut k = b.len();
    while k > 0 && b[k - 1].is_ascii_alphabetic() { k -= 1; }
    if k == b.len() { return ""; }
    while k > 0 && is_regex_space(b[k - 1]) { k -= 1; }
    if k > 0 && b[k - 1] == b'/' { &s[k - 1..] } else { "" }
}

// ── Today's scale ────────────────────────────────────────────────────────────

/// Kotlin `IntensityIntent`: the session's intensity pick.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum IntensityIntent { Light, #[default] Normal, Hard }

impl IntensityIntent {
    /// Kotlin `fromCode`: `light`, `hard`, anything else normal.
    pub fn from_code(code: Option<&str>) -> Self {
        match code { Some("light") => Self::Light, Some("hard") => Self::Hard, _ => Self::Normal }
    }
}

/// Kotlin `Confidence`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Confidence { Low, Medium, High }

/// Kotlin `Recommendation.ReadinessScale`: today's readiness as a bounded percent.
#[derive(Debug, Clone, PartialEq)]
pub struct ReadinessScale { pub percent: i32, pub reason: String, pub confidence: Confidence }

/// Kotlin `BlockPhase`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum BlockPhase { Accumulate, Intensify, Peak, Deload }

impl BlockPhase {
    pub fn progression_scale(self) -> f64 {
        match self { Self::Accumulate => 1.0, Self::Intensify | Self::Peak => 1.05, Self::Deload => 0.85 }
    }
    pub fn display_name(self) -> &'static str {
        match self { Self::Accumulate => "Accumulate", Self::Intensify => "Intensify", Self::Peak => "Peak", Self::Deload => "Deload" }
    }
}

/// Kotlin `BlockPhase.MIN_COMPOSED_SCALE` / `MAX_COMPOSED_SCALE`.
pub const MIN_COMPOSED_SCALE: f64 = 0.80;
pub const MAX_COMPOSED_SCALE: f64 = 1.10;

/// Kotlin `BlockPhase.composedLoadScale`: the phase and today's scale, multiplied and clamped.
pub fn composed_load_scale(phase: Option<BlockPhase>, day_scale: f64) -> f64 {
    (phase.map_or(1.0, BlockPhase::progression_scale) * day_scale).clamp(MIN_COMPOSED_SCALE, MAX_COMPOSED_SCALE)
}

/// A scale closer to 1 than this is unscaled.
pub const SCALE_EPSILON: f64 = 1e-6;
/// Fraction of a grid step [`floor_to_grid`] forgives.
pub const GRID_EPSILON: f64 = 0.02;

/// Today's scale and its note, as `suggestNextLoad` composes them: the intensity pick, else
/// readiness; times the life ramp (whose note then wins); composed with the block's phase.
pub fn day_scale(intensity: IntensityIntent, readiness: Option<&ReadinessScale>, phase: Option<BlockPhase>,
                 life_scale: f64, life_note: Option<&str>, t: &AdaptThresholds) -> (f64, Option<String>) {
    let (today_scale, today_note) = match (intensity, readiness) {
        (IntensityIntent::Normal, Some(r)) => (1.0 + r.percent as f64 / 100.0, Some(if r.percent < 0 {
            format!("eased {}%, readiness low", -r.percent)
        } else {
            format!("+{}%, readiness high", r.percent)
        })),
        (IntensityIntent::Normal, None) => (1.0, None),
        (i, _) => (if i == IntensityIntent::Light { t.intensity_light_scale } else { t.intensity_hard_scale }, Some("intensity adjusted".to_string())),
    };
    let easing = life_scale < 1.0 - SCALE_EPSILON;
    let day = today_scale * life_scale;
    let day_note = if easing {
        let eased = ((1.0 - day) * 100.0).round_ties_even() as i32;
        Some([Some(format!("eased {eased}%")), life_note.map(str::to_string)].into_iter().flatten().collect::<Vec<_>>().join(", "))
    } else { today_note };
    let scale = composed_load_scale(phase, day);
    let note = match phase {
        Some(p) if p.progression_scale() != 1.0 => Some(match day_note {
            None => format!("{} phase", p.display_name().to_lowercase()),
            Some(n) => format!("{n} · {} phase", p.display_name().to_lowercase()),
        }),
        _ => day_note,
    };
    (scale, note)
}

// ── The chip path ────────────────────────────────────────────────────────────

/// Kotlin `Recommendation.WeightChange`.
#[derive(Debug, Clone, PartialEq)]
pub struct WeightChange {
    pub exercise_id: String,
    pub exercise_name: String,
    pub previous_max_lb: f64,
    pub target_weight_lb: f64,
    pub delta_lb: f64,
    pub input_text: String,
    pub reason: String,
    pub confidence: Confidence,
}

/// Kotlin `Recommendation.RepProgression`.
#[derive(Debug, Clone, PartialEq)]
pub struct RepProgression {
    pub exercise_id: String,
    pub exercise_name: String,
    pub from_reps: String,
    pub target_reps: i32,
    pub reason: String,
    pub confidence: Confidence,
}

/// Kotlin `Recommendation.RepRangeShift`.
#[derive(Debug, Clone, PartialEq)]
pub struct RepRangeShift {
    pub exercise_id: String,
    pub exercise_name: String,
    pub from_reps: String,
    pub to_reps: String,
    pub reason: String,
    pub confidence: Confidence,
    pub day_key: String,
}

/// Kotlin `Recommendation.VariationSwap`.
#[derive(Debug, Clone, PartialEq)]
pub struct VariationSwap {
    pub exercise_id: String,
    pub exercise_name: String,
    pub candidate_ids: Vec<String>,
    pub reason: String,
    pub confidence: Confidence,
}

/// What the plateau ladder can say (the progression variants of Kotlin's `Recommendation`).
#[derive(Debug, Clone, PartialEq)]
pub enum Recommendation {
    WeightChange(WeightChange),
    RepRangeShift(RepRangeShift),
    VariationSwap(VariationSwap),
}

/// Everything `suggestNextLoad` takes, with Kotlin's defaults from [`SuggestArgs::new`].
#[derive(Debug, Clone)]
pub struct SuggestArgs<'a> {
    pub exercise_id: &'a str,
    pub exercise_name: &'a str,
    pub prev_sets: &'a [ProgSet],
    pub prev_effort: Option<EffortRating>,
    pub reps_text: &'a str,
    pub unit: ExerciseUnit,
    pub plate_lb: f64,
    pub intensity: IntensityIntent,
    pub readiness: Option<ReadinessScale>,
    pub db_max_lb: Option<f64>,
    pub fast_step: bool,
    pub consolidate: bool,
    pub phase: Option<BlockPhase>,
    pub weight_unit: WeightUnit,
    pub life_scale: f64,
    pub life_note: Option<String>,
}

impl<'a> SuggestArgs<'a> {
    pub fn new(exercise_id: &'a str, exercise_name: &'a str, prev_sets: &'a [ProgSet], prev_effort: Option<EffortRating>,
               reps_text: &'a str, unit: ExerciseUnit, plate_lb: f64) -> Self {
        SuggestArgs {
            exercise_id, exercise_name, prev_sets, prev_effort, reps_text, unit, plate_lb,
            intensity: IntensityIntent::Normal, readiness: None, db_max_lb: None, fast_step: false, consolidate: false,
            phase: None, weight_unit: WeightUnit::Lb, life_scale: 1.0, life_note: None,
        }
    }
}

/// Kotlin `ProgressionAdvisor.suggestNextLoad`: the next load from the previous bout, or `None`
/// when there is no defensible one (cold start, bodyweight, HARD-but-not-brutal at the top).
pub fn suggest_next_load(a: &SuggestArgs, t: &AdaptThresholds) -> Option<WeightChange> {
    if a.unit == ExerciseUnit::Bodyweight { return None; }
    let step = t.load_step_lb(a.weight_unit);
    let working: Vec<ProgSet> = a.prev_sets.iter().filter(|s| !s.assisted && s.weight_lb.is_some()).cloned().collect();
    let prev_max = working.iter().filter_map(|s| s.weight_lb).reduce(f64::max)?;
    let (scale, note) = day_scale(a.intensity, a.readiness.as_ref(), a.phase, a.life_scale, a.life_note.as_deref(), t);
    let effort = read_effort(&working, a.prev_effort, t);
    let range = RepRange::parse(a.reps_text);
    let hit_top = range.is_some_and(|r| working.iter().filter(|s| s.weight_lb == Some(prev_max)).all(|s| s.reps >= r.max));
    let c = Ctx { id: a.exercise_id, name: a.exercise_name, prev_max, unit: a.unit, plate_lb: a.plate_lb, step, scale, note: note.as_deref() };
    if effort.back_off {
        back_off(&c, &effort.back_off_reason)
    } else if hit_top && effort.room_to_progress && a.consolidate {
        same_weight(&c, "calibrated to you: recent jumps haven't stuck, so consolidate this weight first",
            "calibrated to you · recent jumps haven't stuck, so earn this load before the next jump")
    } else if hit_top && effort.room_to_progress {
        progress(&c, a.db_max_lb, a.fast_step)
    } else if let (Some(r), false) = (range, hit_top) {
        same_weight(&c, &format!("keep this weight, and reach {} reps on every set before adding load", r.max),
            &format!("reach {} reps on every set before adding load", r.max))
    } else {
        None
    }
}

struct Ctx<'a> {
    id: &'a str,
    name: &'a str,
    prev_max: f64,
    unit: ExerciseUnit,
    plate_lb: f64,
    step: f64,
    scale: f64,
    note: Option<&'a str>,
}

impl Ctx<'_> {
    fn change(&self, target: f64, input_text: String, reason: String) -> Option<WeightChange> {
        Some(weight_change(self.id, self.name, self.prev_max, target, input_text, reason, Confidence::Medium))
    }
}

fn weight_change(id: &str, name: &str, prev_max: f64, target: f64, input_text: String, reason: String, confidence: Confidence) -> WeightChange {
    WeightChange {
        exercise_id: id.into(), exercise_name: name.into(), previous_max_lb: prev_max, target_weight_lb: target,
        delta_lb: target - prev_max, input_text, reason, confidence,
    }
}

fn with_note(reason: &str, note: Option<&str>) -> String {
    match note { Some(n) => format!("{reason} · {n}"), None => reason.to_string() }
}

/// Kotlin `sameWeightSuggestion`: the keep-going and consolidate cues, scaled.
fn same_weight(c: &Ctx, reason: &str, scaled_reason: &str) -> Option<WeightChange> {
    let scaled = (c.scale - 1.0).abs() > SCALE_EPSILON;
    let target = if !scaled {
        c.prev_max
    } else if c.unit == ExerciseUnit::Plates {
        if c.scale < 1.0 { return None; }
        c.prev_max
    } else if c.scale < 1.0 {
        let f = floor_to_grid(c.prev_max * c.scale, c.step);
        if f > 0.0 { f.min(c.prev_max) } else { c.prev_max }
    } else {
        c.prev_max
    };
    let too_deep = c.scale < 1.0 && c.prev_max - target > c.prev_max * (1.0 - c.scale) * 2.0;
    if too_deep {
        return c.change(c.prev_max, input_text_for(c.prev_max, c.unit, c.plate_lb),
            with_note("no lower weight close enough, so keep the weight and ease the reps", c.note));
    }
    let reason = if target == c.prev_max { with_note(reason, if scaled { c.note } else { None }) } else { with_note(scaled_reason, c.note) };
    c.change(target, input_text_for(target, c.unit, c.plate_lb), reason)
}

/// Kotlin `progressSuggestion`.
fn progress(c: &Ctx, db_max_lb: Option<f64>, fast_step: bool) -> Option<WeightChange> {
    match c.unit {
        ExerciseUnit::Dumbbell | ExerciseUnit::Weight => {
            let inc = if fast_step { c.step * 2.0 } else { c.step };
            let target = floor_to_grid((c.prev_max + inc) * c.scale, c.step);
            let ceiling = db_max_lb.filter(|m| c.unit == ExerciseUnit::Dumbbell && c.prev_max <= *m);
            if target <= 0.0 { return None; }
            match ceiling {
                Some(ceil) if target > ceil => {
                    let capped = floor_to_grid(ceil, c.step);
                    if heavier(capped, c.prev_max, c.step) {
                        c.change(capped, trim(capped), with_note("hit top of range, capped at your heaviest dumbbell", c.note))
                    } else {
                        c.change(c.prev_max, trim(c.prev_max), "at your heaviest dumbbell, so add reps past the range instead".into())
                    }
                }
                _ => c.change(target, trim(target), with_note(
                    if fast_step { "hit top of range · calibrated to you (bigger steps)" } else { "hit top of range" }, c.note)),
            }
        }
        ExerciseUnit::Plates => {
            if c.scale < 1.0 { return None; }
            let target = c.prev_max + c.plate_lb;
            c.change(target, input_text_for(target, ExerciseUnit::Plates, c.plate_lb), "hit top of range".into())
        }
        ExerciseUnit::Bodyweight => None,
    }
}

/// Kotlin `backOffSuggestion`.
fn back_off(c: &Ctx, reason: &str) -> Option<WeightChange> {
    match c.unit {
        ExerciseUnit::Dumbbell | ExerciseUnit::Weight => {
            let target = floor_to_grid((c.prev_max - c.step) * c.scale, c.step);
            if target <= 0.0 { None } else { c.change(target, trim(target), with_note(reason, c.note)) }
        }
        ExerciseUnit::Plates => {
            let target = c.prev_max - c.plate_lb;
            if target < c.plate_lb { None } else { c.change(target, input_text_for(target, ExerciseUnit::Plates, c.plate_lb), reason.into()) }
        }
        ExerciseUnit::Bodyweight => None,
    }
}

/// Kotlin `suggestNextReps`: one more rep for a bodyweight lift once every set cleared the top.
pub fn suggest_next_reps(exercise_id: &str, exercise_name: &str, prev_sets: &[ProgSet], prev_effort: Option<EffortRating>,
                         reps_text: &str, t: &AdaptThresholds) -> Option<RepProgression> {
    let working: Vec<ProgSet> = prev_sets.iter().filter(|s| !s.assisted).cloned().collect();
    let prev_max_reps = working.iter().map(|s| s.reps).max()?;
    if prev_max_reps <= 0 { return None; }
    let range = RepRange::parse(reps_text)?;
    let ok = read_effort(&working, prev_effort, t).room_to_progress;
    if !working.iter().all(|s| s.reps >= range.max) || !ok { return None; }
    Some(RepProgression {
        exercise_id: exercise_id.into(), exercise_name: exercise_name.into(), from_reps: reps_text.into(),
        target_reps: prev_max_reps + 1, reason: "cleared every set, so add a rep".into(), confidence: Confidence::Medium,
    })
}

// ── The snapshot path: the plateau ladder ────────────────────────────────────

/// Kotlin `ExerciseBout`: one earlier session of a lift.
#[derive(Debug, Clone, PartialEq)]
pub struct Bout {
    pub session_started_at: i64,
    pub effort: Option<EffortRating>,
    pub skipped: bool,
    /// The lift actually performed when the slot was swapped; `None` for the slot's own lift.
    pub swapped_name: Option<String>,
    pub sets: Vec<ProgSet>,
    /// The session type key (`normal`, `deload`, `test`, `technique`, `first_back`).
    pub session_type: String,
    /// Kotlin `performedExerciseId`: the library id of the lift actually done; `None` reads as the
    /// slot's own lift. Read by the fatigue regression, the weekly PR count and the watcher.
    pub performed_exercise_id: Option<String>,
}

impl Bout {
    pub fn new(at: i64, effort: Option<EffortRating>, sets: Vec<ProgSet>) -> Self {
        Bout { session_started_at: at, effort, skipped: false, swapped_name: None, sets, session_type: "normal".into(), performed_exercise_id: None }
    }
    /// Kotlin `countsForProgression`: not a test, technique or first-back session.
    pub fn counts_for_progression(&self) -> bool { !matches!(self.session_type.as_str(), "test" | "technique" | "first_back") }
}

/// Kotlin `progressionSeries`: ordinary training with a working set, since the last swap and the
/// last return from a layoff.
pub fn progression_series(history: &[Bout], restart_ms: Option<i64>) -> Vec<Bout> {
    let bouts: Vec<&Bout> = history.iter()
        .filter(|b| b.counts_for_progression())
        .filter(|b| !b.skipped && b.sets.iter().any(ProgSet::is_working_strength_set))
        .collect();
    let boundary = (1..bouts.len()).rev().find(|&i| bouts[i].swapped_name != bouts[i - 1].swapped_name).unwrap_or(0);
    bouts[boundary..].iter().filter(|b| restart_ms.is_none_or(|r| b.session_started_at >= r)).map(|b| (*b).clone()).collect()
}

/// A slot's stall as the ladder reads it (Kotlin `StallRead`).
#[derive(Debug, Clone, PartialEq)]
pub struct StallRead {
    pub bouts: Vec<Bout>,
    pub e1rms: Vec<f64>,
    pub best: f64,
    pub stall: usize,
}

impl StallRead {
    /// A flat line rather than a decline.
    pub fn is_hold(&self, t: &AdaptThresholds) -> bool {
        self.e1rms.last().is_some_and(|l| *l >= self.best * (1.0 - t.stall_tolerance))
    }
}

/// Kotlin `stallRead`: `None` for bodyweight, too little history, or a stall under the gate.
pub fn stall_read(unit: ExerciseUnit, history: Option<&[Bout]>, restart_ms: Option<i64>, t: &AdaptThresholds) -> Option<StallRead> {
    if unit == ExerciseUnit::Bodyweight { return None; }
    let bouts = progression_series(history?, restart_ms);
    if bouts.len() <= t.plateau_min_bouts { return None; }
    let e1rms: Vec<f64> = bouts.iter().filter_map(|b| best_working_e1rm(&b.sets)).collect();
    let mut best = e1rms[0];
    let mut last_improved = 0;
    for (i, e) in e1rms.iter().enumerate().skip(1) {
        if *e > best * (1.0 + t.stall_tolerance) { best = *e; last_improved = i; }
    }
    let stall = e1rms.len() - 1 - last_improved;
    (stall >= t.plateau_min_bouts).then_some(StallRead { bouts, e1rms, best, stall })
}

/// Kotlin `ProgramSlotSnap`, the fields the ladder reads.
#[derive(Debug, Clone, PartialEq)]
pub struct SlotSnap {
    pub exercise_id: String,
    pub name: String,
    pub unit: ExerciseUnit,
    pub reps_text: String,
    pub swap_candidate_ids: Vec<String>,
}

/// Kotlin `ProgramDaySnap`.
#[derive(Debug, Clone, PartialEq)]
pub struct DaySnap { pub day_key: String, pub slots: Vec<SlotSnap> }

/// What `evaluate` reads of Kotlin's `AdaptationSnapshot`.
#[derive(Debug, Clone, Default)]
pub struct Snapshot {
    pub program: Vec<DaySnap>,
    /// Start of every finished, tracked session (any order).
    pub session_starts: Vec<i64>,
    pub history: HashMap<String, Vec<Bout>>,
    pub plate_lb: f64,
    pub max_db_lb: Option<f64>,
    pub weight_unit: WeightUnit,
    /// Offset of the owner's zone from UTC, for calendar days.
    pub zone_offset_ms: i64,
    /// Kotlin `WeightPhase.of(bodyweight) == CUT`, read by the caller (not ported here).
    pub cutting: bool,
}

pub const DAY_MS: i64 = 24 * 60 * 60 * 1000;

fn calendar_day(ms: i64, offset: i64) -> i64 { (ms + offset).div_euclid(DAY_MS) }

/// Kotlin `lastReturnFromLayoffMs`: the first session after the latest gap of 14+ calendar days.
pub fn last_return_from_layoff_ms(session_starts: &[i64], zone_offset_ms: i64) -> Option<i64> {
    let mut s = session_starts.to_vec();
    s.sort_unstable();
    (1..s.len()).rev().find(|&i| calendar_day(s[i], zone_offset_ms) - calendar_day(s[i - 1], zone_offset_ms) >= LAYOFF_MIN_DAYS)
        .map(|i| s[i])
}

/// Kotlin `ProgressionAdvisor.evaluate`: at most one ladder call per lift. A deload week says
/// nothing.
pub fn evaluate(s: &Snapshot, t: &AdaptThresholds, phase: Option<BlockPhase>) -> Vec<Recommendation> {
    if phase == Some(BlockPhase::Deload) { return Vec::new(); }
    let mut out = Vec::new();
    let mut seen = HashSet::new();
    let restart = last_return_from_layoff_ms(&s.session_starts, s.zone_offset_ms);
    for day in &s.program {
        for slot in &day.slots {
            if !seen.insert(slot.exercise_id.clone()) { continue; }
            let Some(read) = stall_read(slot.unit, s.history.get(&slot.exercise_id).map(Vec::as_slice), restart, t) else { continue };
            if s.cutting && read.is_hold(t) { continue; }
            let confidence = if read.stall >= t.high_confidence_stall { Confidence::High } else { Confidence::Medium };
            out.push(plateau_suggestion(&day.day_key, slot, &read.bouts, read.stall, confidence, s.plate_lb, s.max_db_lb,
                t.load_step_lb(s.weight_unit), t));
        }
    }
    out
}

/// Kotlin `cutSuppressedStalls`: the lifts whose flat line is held because the owner is cutting.
pub fn cut_suppressed_stalls(s: &Snapshot, t: &AdaptThresholds) -> Vec<String> {
    if !s.cutting { return Vec::new(); }
    let restart = last_return_from_layoff_ms(&s.session_starts, s.zone_offset_ms);
    let mut seen = HashSet::new();
    let mut out = Vec::new();
    for slot in s.program.iter().flat_map(|d| &d.slots) {
        if !seen.insert(slot.exercise_id.clone()) { continue; }
        if let Some(read) = stall_read(slot.unit, s.history.get(&slot.exercise_id).map(Vec::as_slice), restart, t) {
            if read.is_hold(t) { out.push(slot.exercise_id.clone()); }
        }
    }
    out
}

/// Kotlin `plateauSuggestion`: the highest rung the stall has reached.
#[allow(clippy::too_many_arguments)]
pub fn plateau_suggestion(day_key: &str, slot: &SlotSnap, bouts: &[Bout], stall: usize, confidence: Confidence,
                          plate_lb: f64, max_db_lb: Option<f64>, step: f64, t: &AdaptThresholds) -> Recommendation {
    let prev_max = bouts.last().map_or(0.0, |b| b.sets.iter().filter(|s| s.is_working_strength_set())
        .filter_map(|s| s.weight_lb).fold(f64::NEG_INFINITY, f64::max));
    if stall >= t.swap_after_stalled_bouts && !slot.swap_candidate_ids.is_empty() {
        return Recommendation::VariationSwap(VariationSwap {
            exercise_id: slot.exercise_id.clone(), exercise_name: slot.name.clone(),
            candidate_ids: slot.swap_candidate_ids.iter().take(t.swap_candidate_count).cloned().collect(),
            reason: format!("No estimated-1RM gain on {} in {stall} sessions. A fresh variation can restart progress", slot.name),
            confidence,
        });
    }
    if stall >= t.rep_shift_after_stalled_bouts {
        let range = RepRange::parse(&slot.reps_text);
        let per_side = if range.is_none() { "" } else { per_side_suffix(&slot.reps_text) };
        let to = format!("{}{per_side}", if range.is_some_and(|r| r.max >= 12) { "8-10" } else { "12-15" });
        return Recommendation::RepRangeShift(RepRangeShift {
            exercise_id: slot.exercise_id.clone(), exercise_name: slot.name.clone(), from_reps: slot.reps_text.clone(), to_reps: to,
            reason: format!("{} has stalled for {stall} sessions. Changing the rep range changes the stimulus", slot.name),
            confidence, day_key: day_key.into(),
        });
    }
    let window = &bouts[bouts.len() - stall.min(t.plateau_min_bouts)..];
    let high = window.iter().filter(|b| read_effort(&b.sets, b.effort, t).high_effort).count();
    let reset = match slot.unit {
        ExerciseUnit::Plates => (prev_max - plate_lb).max(plate_lb),
        _ => floor_to_grid(prev_max * (1.0 - t.reset_fraction), step).max(step),
    };
    let wc = |target: f64, reason: String| Recommendation::WeightChange(weight_change(&slot.exercise_id, &slot.name, prev_max, target,
        input_text_for(target, slot.unit, plate_lb), reason, confidence));
    if high >= t.high_effort_count_in_window && reset < prev_max {
        let drop_pct = java_round((1.0 - reset / prev_max) * 100.0);
        return wc(reset, format!("{} stalled {stall} sessions at high effort. Drop ~{drop_pct}% and build back up", slot.name));
    }
    let raw = match slot.unit { ExerciseUnit::Plates => prev_max + plate_lb, _ => floor_to_grid(prev_max + step, step) };
    let ceiling = max_db_lb.filter(|m| slot.unit == ExerciseUnit::Dumbbell && prev_max <= *m);
    let target = match ceiling { Some(c) => raw.min(floor_to_grid(c, step)), None => raw };
    if !heavier(target, prev_max, step) {
        wc(prev_max, format!("{} hasn't gained in {stall} sessions and you're at your heaviest dumbbell, so add reps", slot.name))
    } else {
        wc(target, format!("{} hasn't gained in {stall} sessions but effort has stayed low, so push a small increase", slot.name))
    }
}

// ── Life events: easing back after a break ───────────────────────────────────

/// Kotlin `LifeEvents.LAYOFF_MIN_DAYS`: a gap this long is a layoff.
pub const LAYOFF_MIN_DAYS: i64 = 14;
/// Kotlin `LifeEvents.RAMP_DAYS`: the return ramp lasts this long.
pub const RAMP_DAYS: i64 = 7;
/// Kotlin `LifeEvents.RAMP_SCALE`.
pub const RAMP_SCALE: f64 = 0.9;
/// Kotlin `LifeEvents.STALE_LIFT_DAYS`.
pub const STALE_LIFT_DAYS: i64 = 21;

/// Kotlin `LifeEvents.Layoff`.
#[derive(Debug, Clone, PartialEq)]
pub struct Layoff {
    pub days: i64,
    pub away: bool,
    pub returning: bool,
    pub returned_at_ms: Option<i64>,
    pub gap_start_ms: i64,
}

impl Layoff {
    /// Kotlin `State.loadScale` for this layoff.
    pub fn load_scale(&self) -> f64 { if self.away || self.returning { RAMP_SCALE } else { 1.0 } }
    /// Kotlin `State.loadScaleFrom`: a bout logged since the return already carries the ease.
    pub fn load_scale_from(&self, last_bout_started_at: Option<i64>) -> f64 {
        match self.returned_at_ms {
            None => self.load_scale(),
            Some(r) => if last_bout_started_at.is_some_and(|l| l >= r) { 1.0 } else { self.load_scale() },
        }
    }
    /// Kotlin `State.rampNote`.
    pub fn ramp_note(&self) -> Option<String> {
        if self.away { Some(format!("first session back after {}", gap_phrase(self.days))) }
        else if self.returning { Some(format!("first week back after {}", gap_phrase(self.days))) }
        else { None }
    }
}

/// Kotlin `LifeEvents.layoff` over finished, tracked session starts.
pub fn layoff(session_starts: &[i64], now_ms: i64, zone_offset_ms: i64) -> Option<Layoff> {
    let mut s = session_starts.to_vec();
    s.sort_unstable();
    let last = *s.last()?;
    let days_since = calendar_day(now_ms, zone_offset_ms) - calendar_day(last, zone_offset_ms);
    if days_since >= LAYOFF_MIN_DAYS {
        return Some(Layoff { days: days_since, away: true, returning: false, returned_at_ms: None, gap_start_ms: last });
    }
    for i in (1..s.len()).rev() {
        let gap = calendar_day(s[i], zone_offset_ms) - calendar_day(s[i - 1], zone_offset_ms);
        if gap >= LAYOFF_MIN_DAYS {
            return Some(Layoff { days: gap, away: false, returning: now_ms - s[i] <= RAMP_DAYS * DAY_MS, returned_at_ms: Some(s[i]), gap_start_ms: s[i - 1] });
        }
        if now_ms - s[i] > (RAMP_DAYS + LAYOFF_MIN_DAYS) * DAY_MS { break; }
    }
    None
}

/// Kotlin `LifeEvents.gapPhrase`.
pub fn gap_phrase(days: i64) -> String { if days < 21 { format!("{days} days") } else { format!("{} weeks", days / 7) } }

fn stale_lift_days(last: Option<i64>, now_ms: i64) -> Option<i64> {
    let days = (now_ms - last?) / DAY_MS;
    (days >= STALE_LIFT_DAYS).then_some(days)
}

/// Kotlin `LifeEvents.staleLiftScale`.
pub fn stale_lift_scale(last_bout_started_at: Option<i64>, now_ms: i64) -> f64 {
    if stale_lift_days(last_bout_started_at, now_ms).is_some() { RAMP_SCALE } else { 1.0 }
}

/// Kotlin `LifeEvents.staleLiftNote`.
pub fn stale_lift_note(last_bout_started_at: Option<i64>, now_ms: i64) -> Option<String> {
    stale_lift_days(last_bout_started_at, now_ms).map(|d| format!("first time on this lift in {}", gap_phrase(d)))
}

/// The life scale and note the Kotlin day screen hands `suggestNextLoad`
/// (`DayViewModelBuilders.kt`): the layoff ramp for a lift not trained since the return, a stale
/// lift's ramp, the smaller once, the layoff's note first.
pub fn life_scale(layoff: Option<&Layoff>, last_bout_started_at: Option<i64>, now_ms: i64) -> (f64, Option<String>) {
    let layoff_scale = layoff.map_or(1.0, |l| l.load_scale_from(last_bout_started_at.filter(|_| l.returned_at_ms.is_some())));
    let stale = stale_lift_scale(last_bout_started_at, now_ms);
    let note = if layoff_scale < 1.0 { layoff.and_then(Layoff::ramp_note) } else { None }
        .or_else(|| if stale < 1.0 { stale_lift_note(last_bout_started_at, now_ms) } else { None });
    (layoff_scale.min(stale), note)
}

// ── Shared helpers ───────────────────────────────────────────────────────────

/// Kotlin `floorToGrid`: floor to the grid, forgiving a hair under a line.
pub fn floor_to_grid(weight: f64, grid: f64) -> f64 { (weight / grid + GRID_EPSILON).floor() * grid }

/// Kotlin `heavier`: a real step above, not the same weight read off the grid.
pub fn heavier(target: f64, prev_max: f64, step: f64) -> bool { target > prev_max + step * GRID_EPSILON }

/// Kotlin `Math.round` / `roundToInt`: half up.
fn java_round(x: f64) -> i64 { (x + 0.5).floor() as i64 }

/// Kotlin `ProgressionAdvisor.trim`: a whole value bare, else `"%.1f"` (Locale.US, half up on the
/// shortest decimal, as Java's formatter rounds).
pub fn trim(v: f64) -> String {
    if v % 1.0 == 0.0 { return format!("{}", v as i64); }
    let s = format!("{}", v.abs());
    let (int, frac) = s.split_once('.').unwrap_or((&s, ""));
    let mut digits: Vec<u8> = int.bytes().chain(frac.bytes().take(1)).collect();
    if frac.is_empty() { digits.push(b'0'); }
    if frac.as_bytes().get(1).is_some_and(|d| *d >= b'5') {
        let mut i = digits.len();
        loop {
            if i == 0 { digits.insert(0, b'1'); break; }
            i -= 1;
            if digits[i] == b'9' { digits[i] = b'0'; } else { digits[i] += 1; break; }
        }
    }
    let n = digits.len();
    let body = format!("{}.{}", std::str::from_utf8(&digits[..n - 1]).unwrap_or("0"), digits[n - 1] as char);
    if v < 0.0 { format!("-{body}") } else { body }
}

/// Kotlin `Double.toString` for the values an RPE takes (a whole value prints bare in `EffortModel.trim`).
fn kotlin_double(v: f64) -> String { if v % 1.0 == 0.0 { format!("{}", v as i64) } else { format!("{v}") } }

/// Kotlin `inputTextFor`.
pub fn input_text_for(target_lb: f64, unit: ExerciseUnit, plate_lb: f64) -> String {
    if unit != ExerciseUnit::Plates { return trim(target_lb); }
    let plates = target_lb / plate_lb;
    let whole = java_round(plates);
    if (plates - whole as f64).abs() < 0.01 {
        if whole == 1 { "1 plate".into() } else { format!("{whole} plates") }
    } else {
        format!("{} lb", trim(target_lb))
    }
}

#[cfg(test)]
mod tests;
#[cfg(test)]
mod parity;

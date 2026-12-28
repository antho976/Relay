//! "Build me a plan" (`program/ProgramGenerator.kt`), over the owner's pool only.
//!
//! The Kotlin generator takes an equipment set and an optional frozen id list; the owner's preset
//! is the freeze ([`crate::library::DEVELOPER_FROZEN_IDS`]), under which Kotlin ignores the
//! equipment and draws from `all.filter { it.id in frozenIds }`, which is [`library::POOL`] in its
//! order. So there is no equipment input here. The one weight the generator reads, the heaviest
//! dumbbell (Kotlin's `dbMaxLb`, below `LIGHT_DB_LB` the heavy slots prefer the stack), comes from
//! [`Gear`]. Neither Kotlin's generator nor this one names a load for a lift.
//!
//! Picks are drawn from [`KotlinRandom`] in the same order and with the same arithmetic as Kotlin,
//! so a seed gives the program Kotlin gives for the same inputs.

use crate::gear::Gear;
use crate::library::{self, Difficulty, ExerciseDef, ExerciseTag, ExerciseUnit, MovementPattern, MuscleGroup, ProblemArea};
use crate::program::{goal_profiles, DayArchetype, GeneratedDay, GeneratedExercise, RepScheme};
use crate::rng::KotlinRandom;
use crate::splits::{self, BodyParts};
use crate::volume::{self, Allocation};
use std::collections::{BTreeMap, BTreeSet, HashMap};

const LIKE_BOOST: f64 = 3.0;
const RECENT_PENALTY: f64 = 0.25;
/// How hard a heavy slot favours compounds / a pump slot favours isolation.
const ROLE_MATCH: f64 = 4.0;
const ROLE_MISMATCH: f64 = 0.3;
/// A unilateral compound is a fine accessory but a poor heavy lift.
const ROLE_UNILATERAL: f64 = 0.35;
/// AMRAP and timed movements cannot express a heavy 6-10.
const ROLE_NON_LOADABLE: f64 = 0.5;
/// Total weight a used pattern's candidates share, relative to one fresh candidate.
const PATTERN_REPEAT_PENALTY: f64 = 0.1;
/// A candidate whose pattern is not the slot's preferred one.
const SLOT_PATTERN_MISMATCH: f64 = 0.15;
const LOAD_TIER_HANDHELD: f64 = 0.6;
const LOAD_TIER_BODYWEIGHT: f64 = 0.3;
/// A deload week's volume.
pub const DELOAD_FACTOR: f64 = 0.55;
/// A movement already used earlier this week.
const WEEK_REPEAT_PENALTY: f64 = 0.15;
/// A heaviest dumbbell below this is light: heavy slots then prefer the stack. With the owner's
/// 20 lb pairs this is always on.
pub const LIGHT_DB_LB: f64 = 50.0;
const LIGHT_DB_PENALTY: f64 = 0.3;
/// A movement the coach tried and the watcher failed.
const AVOID_PENALTY: f64 = 0.2;
const SWAP_SAME_PATTERN: f64 = 1.5;
const SWAP_ROLE_MISMATCH: f64 = 0.3;

/// Kotlin `GenerationParams` without what the freeze makes moot (`frozenIds`, the equipment) and
/// without `dbMaxLb`, which [`generate`] reads from [`Gear`].
#[derive(Debug, Clone, PartialEq)]
pub struct GenerationParams {
    pub days_per_week: i32,
    /// "balanced", "arms-shoulders", "upper", "legs".
    pub emphasis: String,
    /// "build_muscle", "get_stronger", "lose_weight", "general_fitness".
    pub goal: String,
    /// "beginner", "intermediate", "advanced".
    pub experience: String,
    /// Movements stressing a flagged area are out.
    pub problem_areas: Vec<ProblemArea>,
    /// Focus (Kotlin's old "priority muscles").
    pub priority_muscles: BTreeSet<MuscleGroup>,
    pub skip_muscles: BTreeSet<MuscleGroup>,
    pub light_muscles: BTreeSet<MuscleGroup>,
    /// Library ids forced into a slot of their muscle when possible.
    pub pinned: BTreeSet<String>,
    pub deload: bool,
    /// The coach's net learned weekly-set adjustment per muscle.
    pub volume_bias: BTreeMap<MuscleGroup, i32>,
    /// Weekly caps measured from this athlete.
    pub personal_caps: BTreeMap<MuscleGroup, i32>,
    /// Movements the coach tried that did not land: softly down-weighted.
    pub avoid: BTreeSet<String>,
    /// "About this long per session", in minutes.
    pub session_minutes: Option<i32>,
    /// New in Avex RS: the most lifts a day holds ([`splits::cap_lifts`]). `None` is Kotlin's
    /// plan, whose longest days hold seven.
    pub max_lifts: Option<u32>,
    /// New in Avex RS: a week reshaped round a skip is made whole again ([`splits::adapt`]):
    /// without the legs it keeps lower-back and core work, and no day is left thin. `false` is
    /// Kotlin's week, and what a plan stored before 2026-12-06 reads as.
    pub adapt: bool,
    /// New in Avex RS (2026-12-28): the week is one of the fixed plans ([`crate::plans`]), nothing
    /// drawn. `false` is Kotlin's draw, and what a plan stored before then reads as.
    pub premade: bool,
}

impl GenerationParams {
    /// Kotlin's defaults: balanced, build muscle, intermediate, nothing else.
    pub fn new(days_per_week: i32) -> Self {
        GenerationParams {
            days_per_week, emphasis: "balanced".into(), goal: "build_muscle".into(), experience: "intermediate".into(),
            problem_areas: Vec::new(), priority_muscles: BTreeSet::new(), skip_muscles: BTreeSet::new(), light_muscles: BTreeSet::new(),
            pinned: BTreeSet::new(), deload: false, volume_bias: BTreeMap::new(), personal_caps: BTreeMap::new(),
            avoid: BTreeSet::new(), session_minutes: None, max_lifts: None, adapt: false, premade: false,
        }
    }

    /// The three body-part sets as one value; a focus that is also skipped or light is dropped.
    pub fn body_parts(&self) -> BodyParts {
        BodyParts {
            skip: self.skip_muscles.clone(), light: self.light_muscles.clone(),
            focus: self.priority_muscles.iter().filter(|m| !self.skip_muscles.contains(m) && !self.light_muscles.contains(m)).copied().collect(),
        }
    }

    /// Whether the week may carry lower-back slots: asked for, the legs out as a whole, and no
    /// lower back flagged as a problem.
    pub(crate) fn keeps_lower_back(&self) -> bool {
        self.adapt && self.body_parts().no_legs() && !self.problem_areas.contains(&ProblemArea::LowerBack)
    }

    /// Whether `d` has no place in a plan with these inputs: its muscle is skipped. The one
    /// exception is a lower-back lift filed under the legs (the hinge) in a week that keeps the
    /// lower back: there it is the back's.
    pub fn leaves_out(&self, d: &ExerciseDef) -> bool {
        self.skip_muscles.contains(&d.muscle) && !(self.keeps_lower_back() && library::trains_lower_back(d.id))
    }

    /// What `d` is in the plan for, in words: its muscle, or the lower back for a lift the plan
    /// keeps for it (the hinge reads "Hamstrings" in a plan that trains the legs).
    pub fn trains(&self, d: &ExerciseDef) -> &'static str {
        if self.keeps_lower_back() && library::trains_lower_back(d.id) { "Lower back" } else { d.muscle.display_name() }
    }

    /// The lifts a slot holding `d` is swapped among: its muscle's (Kotlin's `swapCandidates`), or,
    /// when the plan keeps `d` for the lower back, the lower-back lifts: a hinge kept for the back
    /// does not turn into a leg curl, nor the extension on the floor into a pulldown.
    pub fn swap_pool(&self, d: &ExerciseDef) -> Vec<&'static ExerciseDef> {
        let lower_back = self.keeps_lower_back() && library::trains_lower_back(d.id);
        library::all().filter(|c| if lower_back { library::trains_lower_back(c.id) } else { c.muscle == d.muscle }).collect()
    }

    /// The week's days and slots: Kotlin's split for the body parts, made whole when
    /// [`Self::adapt`] asks, capped at [`Self::max_lifts`].
    fn template(&self) -> Vec<crate::program::DayArchetype> {
        let parts = self.body_parts();
        let mut days = splits::for_days(self.days_per_week, &parts);
        if self.adapt { splits::adapt(&mut days, &parts, self.max_lifts.map(|m| m as usize), self.keeps_lower_back()); }
        if let Some(max) = self.max_lifts { splits::cap_lifts(&mut days, max as usize, &parts.focus); }
        days
    }

    fn allocation(&self, bias: BTreeMap<MuscleGroup, i32>) -> Allocation {
        let parts = self.body_parts();
        let mut focus = volume::emphasis_focus(&self.emphasis);
        focus.extend(parts.focus.iter().copied());
        Allocation {
            focus,
            volume_factor: goal_profiles::volume_factor(&self.experience) * if self.deload { DELOAD_FACTOR } else { 1.0 },
            // A deload lowers the floor to 1 so already-light slots actually drop.
            min_sets: if self.deload { 1 } else { volume::MIN_SETS },
            bias, goal: self.goal.clone(), personal_caps: self.personal_caps.clone(), session_minutes: self.session_minutes,
            light: parts.light, specialize: parts.focus,
        }
    }
}

/// The owner's likes, dislikes and last picks.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Preferences {
    pub liked: BTreeSet<String>,
    pub disliked: BTreeSet<String>,
    /// Movements the last program used, down-weighted for variety.
    pub recent: BTreeSet<String>,
}

/// A one-day re-roll: only `day` is filled (every other day comes back empty), and what the rest of
/// the program uses seeds the week-repeat penalty.
#[derive(Debug, Clone, Copy)]
pub struct Reroll<'a> {
    pub day: &'a str,
    pub used_elsewhere: &'a BTreeSet<String>,
}

/// Kotlin `plannedSetsPerDay`: the sets each day of a split carries, before any pick.
pub fn planned_sets_per_day(days_per_week: i32, experience: &str, goal: &str, session_minutes: Option<i32>) -> Vec<u32> {
    let a = Allocation { volume_factor: goal_profiles::volume_factor(experience), goal: goal.into(), session_minutes, ..Default::default() };
    volume::allocate(&splits::base(days_per_week), &a).iter().map(|d| d.iter().sum()).collect()
}

/// Kotlin `effectiveVolumeBias`: how much of the coach's bias the weekly cap lets through, per muscle.
pub fn effective_volume_bias(params: &GenerationParams) -> BTreeMap<MuscleGroup, i32> {
    if params.volume_bias.is_empty() { return BTreeMap::new(); }
    let template = params.template();
    let totals = |bias: BTreeMap<MuscleGroup, i32>| {
        let sets = volume::allocate(&template, &params.allocation(bias));
        let mut out: BTreeMap<MuscleGroup, i32> = BTreeMap::new();
        for (di, day) in template.iter().enumerate() {
            for (si, slot) in day.targets.iter().enumerate() { *out.entry(slot.muscle).or_default() += sets[di][si] as i32; }
        }
        out
    };
    let (with, without) = (totals(params.volume_bias.clone()), totals(BTreeMap::new()));
    params.volume_bias.keys().map(|m| (*m, with.get(m).unwrap_or(&0) - without.get(m).unwrap_or(&0))).collect()
}

pub(crate) fn difficulty_rank(d: Difficulty) -> u8 { match d { Difficulty::Beginner => 0, Difficulty::Intermediate => 1, Difficulty::Advanced => 2 } }

/// A whole program from `seed`.
pub fn generate(params: &GenerationParams, gear: &Gear, prefs: &Preferences, seed: i64) -> Vec<GeneratedDay> {
    generate_with(params, gear, prefs, seed, None)
}

/// [`generate`], or one day of it re-rolled.
pub fn generate_with(params: &GenerationParams, gear: &Gear, prefs: &Preferences, seed: i64, reroll: Option<Reroll>) -> Vec<GeneratedDay> {
    if params.premade { return crate::plans::week(params, prefs); }
    let mut rng = KotlinRandom::new(seed);
    let template = params.template();
    let sets_by_day = volume::allocate(&template, &params.allocation(params.volume_bias.clone()));
    let max_difficulty = difficulty_rank(goal_profiles::max_difficulty(&params.experience));
    let db_max_lb = gear.heaviest_dumbbell();
    // Every filter that applies before selection, per muscle, shared by the slots and the pins.
    let mut by_muscle: HashMap<MuscleGroup, Vec<&'static ExerciseDef>> = HashMap::new();
    let mut candidates_for = |m: MuscleGroup| -> Vec<&'static ExerciseDef> {
        by_muscle.entry(m).or_insert_with(|| {
            let allowed: Vec<&'static ExerciseDef> = library::POOL.iter()
                .filter(|d| d.muscle == m && !prefs.disliked.contains(d.id))
                .filter(|d| !d.contraindications().iter().any(|a| params.problem_areas.contains(a)))
                // The experience ceiling, before the fallback decision.
                .filter(|d| difficulty_rank(d.difficulty) <= max_difficulty)
                .collect();
            // Bodyweight stand-ins only when nothing owned can train the muscle.
            let owned: Vec<_> = allowed.iter().copied().filter(|d| !d.fallback_only).collect();
            if owned.is_empty() { allowed } else { owned }
        }).clone()
    };
    // A lower-back slot (`splits::adapt`) draws from the lower-back lifts, whatever muscle each is
    // filed under, behind the same filters: a hinge slot the hinges, the other the rest, the
    // dumbbell lift ahead of its bodyweight stand-in.
    let lower_back_for = |pattern: Option<MovementPattern>| -> Vec<&'static ExerciseDef> {
        let allowed: Vec<&'static ExerciseDef> = library::POOL.iter()
            .filter(|d| library::trains_lower_back(d.id) && !prefs.disliked.contains(d.id))
            .filter(|d| !d.contraindications().iter().any(|a| params.problem_areas.contains(a)))
            .filter(|d| difficulty_rank(d.difficulty) <= max_difficulty)
            .collect();
        let hinge = pattern == Some(MovementPattern::Hinge);
        let kind: Vec<_> = allowed.iter().copied().filter(|d| (d.pattern() == MovementPattern::Hinge) == hinge).collect();
        let pool = if kind.is_empty() { allowed } else { kind };
        let owned: Vec<_> = pool.iter().copied().filter(|d| !d.fallback_only).collect();
        if owned.is_empty() { pool } else { owned }
    };
    // Picks across the whole week, so a muscle trained on two days gets different movements.
    let mut used_in_week: BTreeSet<&str> = reroll.map(|r| r.used_elsewhere.iter().map(String::as_str).collect()).unwrap_or_default();
    let mut out = Vec::with_capacity(template.len());
    for (di, day) in template.iter().enumerate() {
        let mut gd = GeneratedDay {
            key: day.key.clone(), name: day.name.clone(), word: day.word.clone(), accent_hex: day.accent_hex.clone(),
            archetype: day.key.clone(), exercises: Vec::new(),
        };
        if reroll.is_some_and(|r| r.day != day.key) { out.push(gd); continue; }
        let mut used_in_day: BTreeSet<&str> = BTreeSet::new();
        let mut used_patterns: BTreeSet<MovementPattern> = BTreeSet::new();
        let pinned_for = place_pins(day, &sets_by_day[di], &params.pinned, &mut candidates_for);
        // A pin goes on a later slot of its muscle; the slots before it must not draw it too.
        let reserved: BTreeSet<&str> = pinned_for.values().map(|d| d.id).collect();
        for (si, slot) in day.targets.iter().enumerate() {
            let sets = sets_by_day[di][si];
            if sets == 0 { continue; }
            // Never the same movement twice in a day: an exhausted pool drops the slot.
            let of_slot = if slot.lower_back { lower_back_for(slot.pattern) } else { candidates_for(slot.muscle) };
            let candidates: Vec<&ExerciseDef> = of_slot.into_iter()
                .filter(|d| !used_in_day.contains(d.id) && !reserved.contains(d.id)).collect();
            // A heavy slot leads with a compound when one is available.
            let slot_pool: Vec<&ExerciseDef> = if slot.scheme == RepScheme::Strength {
                let c: Vec<_> = candidates.iter().copied().filter(|d| d.has_tag(ExerciseTag::Compound)).collect();
                if c.is_empty() { candidates } else { c }
            } else { candidates };
            let prefer_stack = slot.scheme == RepScheme::Strength && db_max_lb.unwrap_or(f64::MAX) < LIGHT_DB_LB
                && slot_pool.iter().any(|d| matches!(d.unit, ExerciseUnit::Plates | ExerciseUnit::Weight) && !is_handheld(d) && d.has_tag(ExerciseTag::Compound));
            let mut pattern_counts: HashMap<MovementPattern, u32> = HashMap::new();
            for d in &slot_pool { *pattern_counts.entry(d.pattern()).or_default() += 1; }
            let pick = match pinned_for.get(&si) {
                Some(p) => *p,
                None => {
                    let weight = |d: &ExerciseDef| {
                        let like_w = if prefs.liked.contains(d.id) { LIKE_BOOST } else { 1.0 };
                        let recent_w = if prefs.recent.contains(d.id) { RECENT_PENALTY } else { 1.0 };
                        let week_w = if used_in_week.contains(d.id) { WEEK_REPEAT_PENALTY } else { 1.0 };
                        let pattern = d.pattern();
                        let pattern_w = if pattern != MovementPattern::Isolation && used_patterns.contains(&pattern) {
                            PATTERN_REPEAT_PENALTY / *pattern_counts.get(&pattern).unwrap_or(&1) as f64
                        } else { 1.0 };
                        let slot_pattern_w = if slot.pattern.is_some_and(|p| p != pattern) { SLOT_PATTERN_MISMATCH } else { 1.0 };
                        let stack_w = if prefer_stack && is_handheld(d) { LIGHT_DB_PENALTY } else { 1.0 };
                        let avoid_w = if params.avoid.contains(d.id) { AVOID_PENALTY } else { 1.0 };
                        // Kotlin's order of multiplication, so the draws match to the bit.
                        like_w * recent_w * week_w * role_factor(d, slot.scheme) * pattern_w * slot_pattern_w * d.pick_bias * stack_w * avoid_w
                    };
                    match weighted_pick(&slot_pool, &mut rng, weight) { Some(p) => p, None => continue }
                }
            };
            used_in_day.insert(pick.id);
            used_in_week.insert(pick.id);
            if pick.pattern() != MovementPattern::Isolation { used_patterns.insert(pick.pattern()); }
            gd.exercises.push(GeneratedExercise { lib_id: pick.id.into(), sets, reps: reps_for(pick, slot.scheme, &params.goal).into() });
        }
        // An unfillable day stays empty; nothing is borrowed to make it look populated.
        out.push(gd);
    }
    out
}

/// Which slot each pinned movement takes on `day`: a compound pin the muscle's heavy slot (then its
/// first), an isolation pin its last pump slot, then its last hypertrophy slot, never a heavy one.
fn place_pins(
    day: &DayArchetype, sets: &[u32], pinned: &BTreeSet<String>,
    candidates_for: &mut impl FnMut(MuscleGroup) -> Vec<&'static ExerciseDef>,
) -> BTreeMap<usize, &'static ExerciseDef> {
    let mut taken: BTreeMap<usize, &'static ExerciseDef> = BTreeMap::new();
    // BTreeSet iterates sorted, as Kotlin's `pinned.sorted()`.
    for id in pinned {
        let Some(def) = library::by_id(id) else { continue };
        // Honoured only after every filter a slot honours.
        if !candidates_for(def.muscle).iter().any(|d| d.id == id) { continue; }
        if taken.values().any(|d| d.id == id) { continue; }
        let open: Vec<usize> = (0..day.targets.len())
            .filter(|&i| day.targets[i].muscle == def.muscle && !day.targets[i].lower_back && sets[i] > 0 && !taken.contains_key(&i)).collect();
        let scheme = |i: &usize| day.targets[*i].scheme;
        let slot = if def.has_tag(ExerciseTag::Compound) {
            open.iter().find(|i| scheme(i) == RepScheme::Strength).or(open.first())
        } else {
            open.iter().rev().find(|i| scheme(i) == RepScheme::Pump).or_else(|| open.iter().rev().find(|i| scheme(i) == RepScheme::Hypertrophy))
        };
        if let Some(&slot) = slot { taken.insert(slot, def); }
    }
    taken
}

/// Kotlin `rankSwapCandidates`: the swap pool for a slot holding `current`, best first (stable on
/// ties): same role, then the same pattern (a fresh variation restarts a stall), loadable ahead of
/// handheld and bodyweight for a compound, the pick bias last. `exclude` (the day's other movements)
/// never appears.
pub fn rank_swap_candidates(current: &ExerciseDef, pool: &[&'static ExerciseDef], exclude: &BTreeSet<String>) -> Vec<&'static ExerciseDef> {
    let compound = current.has_tag(ExerciseTag::Compound);
    let pattern = current.pattern();
    let eligible: Vec<_> = pool.iter().copied().filter(|d| d.id != current.id && !exclude.contains(d.id)).collect();
    let owned: Vec<_> = eligible.iter().copied().filter(|d| !d.fallback_only).collect();
    let mut ranked = if owned.is_empty() { eligible } else { owned };
    let score = |d: &ExerciseDef| {
        let role = if d.has_tag(ExerciseTag::Compound) == compound { 1.0 } else { SWAP_ROLE_MISMATCH };
        let load = if compound { load_tier(d) * if is_numeric_reps(d.default_reps) { 1.0 } else { ROLE_NON_LOADABLE } } else { 1.0 };
        let same = if d.pattern() == pattern { SWAP_SAME_PATTERN } else { 1.0 };
        role * load * same * d.pick_bias
    };
    ranked.sort_by(|a, b| score(b).total_cmp(&score(a)));
    ranked
}

/// Heavy slots favour bilateral, loadable compounds; pump slots favour isolation.
fn role_factor(d: &ExerciseDef, scheme: RepScheme) -> f64 {
    match scheme {
        RepScheme::Strength => {
            if !d.has_tag(ExerciseTag::Compound) { ROLE_MISMATCH }
            else if is_unilateral(d) { ROLE_UNILATERAL }
            else if !is_numeric_reps(d.default_reps) { ROLE_NON_LOADABLE }
            else { ROLE_MATCH * load_tier(d) }
        }
        RepScheme::Pump => if d.has_tag(ExerciseTag::Isolation) { 2.0 } else { 0.5 },
        RepScheme::Hypertrophy => 1.0,
    }
}

fn load_tier(d: &ExerciseDef) -> f64 {
    if d.unit == ExerciseUnit::Bodyweight { LOAD_TIER_BODYWEIGHT } else if is_handheld(d) { LOAD_TIER_HANDHELD } else { 1.0 }
}

/// Dumbbell or kettlebell: a load that tops out at the heaviest one owned.
fn is_handheld(d: &ExerciseDef) -> bool { d.unit == ExerciseUnit::Dumbbell || d.equipment.contains(&library::Equipment::Kettlebell) }

/// Per-side movements: per-leg reps or the LUNGE pattern.
fn is_unilateral(d: &ExerciseDef) -> bool { d.default_reps.contains('/') || d.pattern() == MovementPattern::Lunge }

/// `^\d+(-\d+)?$`: "8-10" and "15" take the slot's reps; "AMRAP", "30-60s", "10/leg" keep their own.
fn is_numeric_reps(reps: &str) -> bool {
    let digits = |p: &str| !p.is_empty() && p.bytes().all(|b| b.is_ascii_digit());
    match reps.split_once('-') { Some((a, b)) => digits(a) && digits(b), None => digits(reps) }
}

/// Reps for `d` in a `scheme` slot. Non-numeric and fixed-rep movements keep their own range, as
/// does an unloaded bodyweight compound; an isolation under `get_stronger` gets 12-15 in a pump slot
/// and 8-12 elsewhere; an isolation stranded in a heavy slot gets the hypertrophy range.
fn reps_for(d: &ExerciseDef, scheme: RepScheme, goal: &str) -> &'static str {
    let compound = d.has_tag(ExerciseTag::Compound);
    if !is_numeric_reps(d.default_reps) || d.fixed_reps || (d.fallback_only && d.unit == ExerciseUnit::Bodyweight && compound) { d.default_reps }
    else if !compound && goal == "get_stronger" { if scheme == RepScheme::Pump { "12-15" } else { "8-12" } }
    else if !compound && scheme == RepScheme::Strength { goal_profiles::reps(goal, RepScheme::Hypertrophy) }
    else { goal_profiles::reps(goal, scheme) }
}

/// One draw: each weight floored at 0.0001, a point in the total, the item it lands on.
fn weighted_pick(items: &[&'static ExerciseDef], rng: &mut KotlinRandom, weight: impl Fn(&ExerciseDef) -> f64) -> Option<&'static ExerciseDef> {
    if items.is_empty() { return None; }
    let weights: Vec<f64> = items.iter().map(|d| weight(d).max(0.0001)).collect();
    let total: f64 = weights.iter().sum();
    let mut r = rng.next_double() * total;
    for (i, w) in weights.iter().enumerate() {
        r -= w;
        if r <= 0.0 { return Some(items[i]); }
    }
    items.last().copied()
}

#[cfg(test)]
mod tests;

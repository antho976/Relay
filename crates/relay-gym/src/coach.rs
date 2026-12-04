//! The coach on the owner's gear (Avex RS stage 3, RS_SPEC 1.2, 1.3 and 2). New: the Kotlin coach
//! moved a dumbbell by 2.5 lb and knew one "heaviest dumbbell" number; this layer puts
//! [`crate::progression`] (the Kotlin rules, ported) on the owner's [`Gear`], so no target, cue,
//! reset, deload or advice ever names a load the owner does not have.
//!
//! - **The stack** moves one plate at a time, which is what Kotlin's PLATES rules already do: a
//!   progress or a micro-load is one plate up, a back-off or a stall reset one plate down (never
//!   under one plate), and now never past the stack's last plate. A lift at the last plate is a
//!   fixed weight, like a dumbbell at the heaviest pair.
//! - **A dumbbell** has only the owned pairs. Between them progress is reps in a range that widens
//!   (8–12, then 12–15, then 15–20); the move to the next pair happens only when last time's reps
//!   predict a usable set there ([`GearThresholds::min_jump_reps`]).
//! - **Easing is reps, not load** (a low-readiness day, an intensity pick of light, a deload week,
//!   the first week back after a break): the load stays and each set's target drops a rep or two,
//!   never under the range.
//! - **A stall at a fixed weight** climbs [`FixedRung`]s: widen the range, a harder variation from
//!   the pool, slower reps, then the gear advice.
//! - **Gear advice** ([`gear_advice`]) names the pair to buy, read from effort, not reps alone.
//!
//! Pure: no store, no clock.

use crate::e1rm::epley;
use crate::gear::{Gear, LOAD_EPS_LB};
use crate::library::{self, ExerciseUnit};
use crate::progression::{self as p, AdaptThresholds, BlockPhase, Bout, Confidence, IntensityIntent, ProgSet, ReadinessScale, RepRange};
use crate::units::trim_decimal;

/// Every number the gear rules use. Those RS_SPEC gives are marked; the rest were chosen here.
#[derive(Debug, Clone, PartialEq)]
pub struct GearThresholds {
    /// The bands a fixed-weight lift's range widens through (RS_SPEC 1.2: 8–12, 12–15, 15–20).
    pub bands: Vec<RepRange>,
    /// Reps predicted at the next pair before a dumbbell lift moves up (RS_SPEC 1.2: the bottom of
    /// the first band, 8).
    pub min_jump_reps: i32,
    /// A set's reps-it-could-have-done at which a lift is past its load (RS_SPEC 2: 20).
    pub outgrown_reps: i32,
    /// Workouts running the condition must hold (RS_SPEC 2: two).
    pub outgrown_workouts: usize,
    /// Reps predicted at a size to call it usable (RS_SPEC 2: 8).
    pub usable_reps: i32,
    /// Predicted reps at the next owned pair under which a lift is between sizes (RS_SPEC 2: 6).
    pub between_sizes_reps: i32,
    /// Lifts that must agree before the advice is made (RS_SPEC 2: 3).
    pub advice_min_lifts: usize,
    /// The pair sizes sold, lightest first. Chosen: every 5 lb from 5 to 100.
    pub sizes_lb: Vec<f64>,
    /// Reps taken off each set on an eased day: a small ease (a scale above
    /// [`Self::deep_ease_scale`]) one, a deep one two. Chosen (RS_SPEC 1.2 says "a rep or two").
    pub small_ease_reps: i32,
    pub deep_ease_reps: i32,
    /// A scale at or under this is a deep ease: the 0.9 layoff ramp, a light pick, a deload week.
    /// Chosen.
    pub deep_ease_scale: f64,
    /// The cue the slower-reps rung writes (RS_SPEC 1.3's example).
    pub tempo_cue: String,
    /// Weeks "Not now" keeps the gear advice quiet (RS_SPEC 2: eight).
    pub advice_quiet_weeks: i64,
}

impl Default for GearThresholds {
    fn default() -> Self {
        GearThresholds {
            bands: vec![RepRange { min: 8, max: 12 }, RepRange { min: 12, max: 15 }, RepRange { min: 15, max: 20 }],
            min_jump_reps: 8, outgrown_reps: 20, outgrown_workouts: 2, usable_reps: 8, between_sizes_reps: 6,
            advice_min_lifts: 3, sizes_lb: (1..=20).map(|i| i as f64 * 5.0).collect(),
            small_ease_reps: 1, deep_ease_reps: 2, deep_ease_scale: 0.9, tempo_cue: "3 second lowering".into(),
            advice_quiet_weeks: 8,
        }
    }
}

/// What today asks of every lift: Kotlin's day scale inputs.
#[derive(Debug, Clone, Default)]
pub struct Day {
    pub intensity: IntensityIntent,
    pub readiness: Option<ReadinessScale>,
    pub phase: Option<BlockPhase>,
    /// The layoff or stale-lift ramp ([`p::life_scale`]); 0.0 reads as 1.0.
    pub life_scale: f64,
    pub life_note: Option<String>,
}

/// A load the owner has.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum TargetLoad {
    /// One dumbbell's pounds (an owned pair).
    Lb(f64),
    /// A whole plate count on the stack.
    Plates(u32),
    Bodyweight,
}

/// One planned set.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct SetPlan {
    pub load: Option<TargetLoad>,
    pub reps: Option<i32>,
}

/// A lift's plan for today.
#[derive(Debug, Clone, PartialEq)]
pub struct LiftPlan {
    pub sets: Vec<SetPlan>,
    /// The range today's reps are drawn from ("12-15"); `None` when the rep text is not a range.
    pub range: Option<RepRange>,
    /// Why, in the coach's words.
    pub reason: String,
    /// The card's accent cue: "try 20 lb", "try 11 reps"; `None` when today repeats last time.
    pub cue: Option<String>,
}

/// One lift as the per-set rule reads it.
#[derive(Debug, Clone)]
pub struct LiftInput<'a> {
    pub unit: ExerciseUnit,
    /// The slot's rep text (`program_slot.reps`): the base range, or a band the ladder widened to.
    pub reps_text: &'a str,
    /// The last finished bout of the lift, if any.
    pub last: Option<&'a Bout>,
    pub sets: usize,
}

/// The bands a lift with base range `r0` climbs: `r0`, then every band that starts at or above
/// its top.
pub fn band_seq(r0: RepRange, gt: &GearThresholds) -> Vec<RepRange> {
    std::iter::once(r0).chain(gt.bands.iter().copied().filter(|b| b.min >= r0.max && b.max > r0.max)).collect()
}

/// The band last time's reps put a fixed-weight lift in: the highest whose bottom they passed (so
/// reps at the top of a band stay in it, and the widening is announced when they reach it).
pub fn current_band(seq: &[RepRange], min_top_reps: i32) -> RepRange {
    *seq.iter().rev().find(|b| min_top_reps > b.min).unwrap_or(&seq[0])
}

/// The reps one set could have done: reps plus reps left (10 minus its RPE, rounded down). A set
/// to failure, past failure, or with no RPE logged has none left (RS_SPEC 2).
pub fn capacity(s: &ProgSet) -> i32 {
    let past = s.to_failure || s.set_type.as_deref().is_some_and(|t| matches!(t, "drop" | "myo" | "rest_pause" | "negative"));
    let left = if past { 0 } else { s.rpe.map_or(0, |r| (10.0 - r).max(0.0).floor() as i32) };
    s.reps + left
}

/// The reps an estimated max predicts at `load`, by the inverse of Epley: `30 × (e1rm / load − 1)`,
/// rounded down (a hair forgiven, so 10.0 is not 9).
pub fn predicted_reps(e1rm: f64, load: f64) -> i32 {
    if load <= 0.0 { return 0; }
    (30.0 * (e1rm / load - 1.0) + 1e-9).floor() as i32
}

fn ease_of(scale: f64, gt: &GearThresholds) -> i32 {
    if scale >= 1.0 - p::SCALE_EPSILON { 0 } else if scale <= gt.deep_ease_scale + p::SCALE_EPSILON { gt.deep_ease_reps } else { gt.small_ease_reps }
}

fn load_of(unit: ExerciseUnit, lb: f64, gear: &Gear) -> TargetLoad {
    if unit == ExerciseUnit::Plates { TargetLoad::Plates((lb / gear.plate_lb).round() as u32) } else { TargetLoad::Lb(lb) }
}

fn say_load(unit: ExerciseUnit, lb: f64, gear: &Gear) -> String {
    if unit == ExerciseUnit::Plates {
        let n = (lb / gear.plate_lb).round() as u32;
        if n == 1 { "1 plate".into() } else { format!("{n} plates") }
    } else { format!("{} lb", trim_decimal(lb)) }
}

fn range_text(r: RepRange) -> String { if r.min == r.max { r.min.to_string() } else { format!("{}-{}", r.min, r.max) } }

/// The owned load to plan from when last time's weight is `lb`: itself if owned, else the
/// heaviest owned load under it, else the lightest owned.
pub fn owned_at_or_below(unit: ExerciseUnit, lb: f64, gear: &Gear) -> Option<f64> {
    if gear.is_available(unit, lb) { return Some(lb); }
    gear.next_down(unit, lb).or_else(|| gear.nearest(unit, lb))
}

/// Today's plan for one lift: Kotlin's double progression, back-off and day scale, on the gear.
/// Dumbbell and stack lifts get an owned load on every set; bodyweight gets Kotlin's rep
/// progression; a free-load lift ([`ExerciseUnit::Weight`], none in the pool) gets Kotlin's chip as is.
pub fn plan_lift(lift: &LiftInput, day: &Day, gear: &Gear, t: &AdaptThresholds, gt: &GearThresholds) -> LiftPlan {
    let range = RepRange::parse(lift.reps_text);
    let life = if day.life_scale > 0.0 { day.life_scale } else { 1.0 };
    let (scale, note) = p::day_scale(day.intensity, day.readiness.as_ref(), day.phase, life, day.life_note.as_deref(), t);
    let ease = ease_of(scale, gt);
    let n = lift.sets.max(1);
    let last_sets: Vec<ProgSet> = lift.last.map(|b| b.sets.iter().filter(|s| s.set_type.as_deref() != Some(p::SET_TYPE_WARMUP)).cloned().collect()).unwrap_or_default();
    let effort = lift.last.map(|b| p::read_effort(&b.sets, b.effort, t));
    let low = range.map(|r| r.min);
    let fresh = |load: Option<TargetLoad>, why: &str| LiftPlan {
        sets: vec![SetPlan { load, reps: low.map(|l| (l - ease).max(range.map_or(l, |r| r.min))) }; n], range, reason: why.into(), cue: None,
    };
    match lift.unit {
        ExerciseUnit::Bodyweight => {
            let reps = lift.last.and_then(|b| p::suggest_next_reps("", "", &b.sets, b.effort, lift.reps_text, t));
            if last_sets.is_empty() { return fresh(Some(TargetLoad::Bodyweight), "first time: set your baseline"); }
            let sets = (0..n).map(|i| {
                let last = last_sets.get(i).or(last_sets.last()).map(|s| s.reps);
                let r = reps.as_ref().map(|r| r.target_reps).or(last).map(|r| (r - ease).max(1));
                SetPlan { load: Some(TargetLoad::Bodyweight), reps: r }
            }).collect();
            let reason = reps.as_ref().map_or_else(|| "match last time".to_string(), |r| r.reason.clone());
            return LiftPlan { cue: reps.map(|r| format!("try {} reps", r.target_reps)), sets, range, reason };
        }
        ExerciseUnit::Weight => {
            let a = p::SuggestArgs { intensity: day.intensity, readiness: day.readiness.clone(), phase: day.phase, life_scale: life,
                life_note: day.life_note.clone(), ..p::SuggestArgs::new("", "", &last_sets, lift.last.and_then(|b| b.effort), lift.reps_text, lift.unit, gear.plate_lb) };
            let s = p::suggest_next_load(&a, t);
            let sets = (0..n).map(|i| SetPlan {
                load: s.as_ref().map(|w| TargetLoad::Lb(w.target_weight_lb)),
                reps: last_sets.get(i).or(last_sets.last()).map(|x| x.reps).or(low),
            }).collect();
            return LiftPlan { cue: s.as_ref().filter(|w| w.delta_lb != 0.0).map(|w| format!("try {} lb", w.input_text)),
                reason: s.map_or_else(String::new, |w| w.reason), sets, range };
        }
        _ => {}
    }
    let unit = lift.unit;
    let lightest = || if unit == ExerciseUnit::Plates { gear.nearest(unit, gear.plate_lb) } else { gear.dumbbells().first().copied() };
    let working: Vec<&ProgSet> = last_sets.iter().filter(|s| s.is_working_strength_set()).collect();
    let Some(prev_max) = working.iter().filter_map(|s| s.weight_lb).reduce(f64::max) else {
        return fresh(lightest().map(|lb| load_of(unit, lb, gear)), "first time: set your baseline");
    };
    let Some(load0) = owned_at_or_below(unit, prev_max, gear) else {
        return fresh(None, "nothing in your gear fits this lift");
    };
    let with_note = |s: String| match (&note, ease) {
        (Some(n), 0) => format!("{s} · {n}"),
        (Some(n), e) => format!("{s} · {e} rep{} easier: {n}", if e == 1 { "" } else { "s" }),
        (None, _) => s,
    };
    let top: Vec<&&ProgSet> = working.iter().filter(|s| s.weight_lb == Some(prev_max)).collect();
    let min_top = top.iter().map(|s| s.reps).min().unwrap_or(0);
    let best = working.iter().map(|s| epley(s.weight_lb.unwrap_or_default(), s.reps)).fold(0.0, f64::max);
    let last_reps = |i: usize| last_sets.get(i).or(last_sets.last()).map_or(min_top, |s| s.reps);
    let Some(r0) = range else {
        // AMRAP or a timed text: the load holds, the reps are last time's.
        let sets = (0..n).map(|i| SetPlan { load: Some(load_of(unit, load0, gear)), reps: Some(last_reps(i)) }).collect();
        return LiftPlan { sets, range, reason: "match last time".into(), cue: None };
    };
    let up = gear.next_up(unit, load0);
    // The stack moves while it has a plate left; a dumbbell lift and a stack at its top are fixed.
    let movable = unit == ExerciseUnit::Plates && up.is_some();
    let seq = if movable { vec![r0] } else { band_seq(r0, gt) };
    let plan = |load: f64, band: RepRange, reps: &dyn Fn(usize) -> i32, reason: String| -> LiftPlan {
        let sets: Vec<SetPlan> = (0..n).map(|i| SetPlan {
            load: Some(load_of(unit, load, gear)),
            reps: Some((reps(i).clamp(band.min, band.max) - ease).max(band.min)),
        }).collect();
        let cue = if (load - prev_max).abs() > LOAD_EPS_LB { Some(format!("try {}", say_load(unit, load, gear))) }
            else { sets[0].reps.filter(|r| *r > last_reps(0)).map(|r| format!("try {r} reps")) };
        LiftPlan { sets, range: Some(band), reason: with_note(reason), cue }
    };
    if (load0 - prev_max).abs() > LOAD_EPS_LB {
        // Last time's weight is not one the owner has (old history, a pair since gone): plan from
        // the owned load under it at the reps its estimated max predicts there.
        let pred = predicted_reps(best, load0);
        let band = if movable { r0 } else { current_band(&seq, pred) };
        return plan(load0, band, &|_| pred, format!("{} is not in your gear, so {} at the reps it predicts", say_load(unit, prev_max, gear), say_load(unit, load0, gear)));
    }
    let effort = effort.unwrap_or(p::EffortReading { back_off: false, back_off_reason: String::new(), room_to_progress: true, high_effort: false });
    let band = if movable { r0 } else { current_band(&seq, min_top) };
    if effort.back_off {
        let down = gear.next_down(unit, load0);
        // The stack steps down a plate (Kotlin's PLATES back-off). A dumbbell steps down a pair
        // only when last time fell under the range; otherwise it keeps the pair and drops a rep.
        if let Some(d) = down.filter(|_| unit == ExerciseUnit::Plates || min_top < r0.min) {
            let pred = predicted_reps(best, d);
            return plan(d, r0, &|_| pred, effort.back_off_reason.clone());
        }
        return plan(load0, band, &|i| last_reps(i) - 1, format!("{}, so one rep less at the same weight", effort.back_off_reason));
    }
    let hit_top = min_top >= band.max;
    if hit_top && effort.room_to_progress {
        if let Some(u) = up {
            let pred = predicted_reps(best, u);
            if movable {
                return plan(u, r0, &|_| pred, "hit top of range".into());
            }
            if pred >= gt.min_jump_reps {
                // A new pair goes back to the first band, or the slot's own range if it is lower.
                let base = if gt.bands.get(1).is_some_and(|b| r0.min >= b.min) { gt.bands[0] } else { r0 };
                return plan(u, base, &|_| pred, format!("hit top of range, and {} × {min_top} predicts {pred} reps at {}",
                    say_load(unit, load0, gear), say_load(unit, u, gear)));
            }
        }
        let next = seq.iter().find(|b| b.min >= band.max && b.max > band.max).copied();
        let why = match up {
            Some(u) => match predicted_reps(best, u) {
                r if r < 1 => format!("{} × {min_top} predicts not one rep at {}", say_load(unit, load0, gear), say_load(unit, u, gear)),
                r => format!("{} × {min_top} predicts {r} at {}", say_load(unit, load0, gear), say_load(unit, u, gear)),
            },
            None if unit == ExerciseUnit::Plates => "at the last plate".into(),
            None => "at your heaviest dumbbell".into(),
        };
        return match next {
            Some(b) => plan(load0, b, &|i| last_reps(i) + 1, format!("hit top of range; {why}, so the range moves up to {}", range_text(b))),
            None => plan(load0, band, &|_| band.max, format!("top of {} reached; {why}: see the gear advice", range_text(band))),
        };
    }
    if effort.room_to_progress {
        plan(load0, band, &|i| last_reps(i) + 1, format!("keep this weight, and reach {} reps on every set", band.max))
    } else {
        plan(load0, band, &last_reps, "last time was hard, so match it before adding reps".into())
    }
}

// ── The stall ladder at a fixed weight (RS_SPEC 1.3) ──────────────────────────

/// A rung of the fixed-weight ladder. Each says what the weekly pass writes, and where.
#[derive(Debug, Clone, PartialEq)]
pub enum FixedRung {
    /// `program_slot.reps` becomes `to`.
    Widen { from: String, to: String },
    /// `program_slot.exercise_id` becomes `to_id`, `original_exercise_id` keeps the lift it was.
    Harder { to_id: String, to_name: String },
    /// `program_slot.cue` becomes the cue.
    Tempo { cue: String },
    /// Nothing left at this weight: the lift counts toward [`gear_advice`].
    Gear,
}

/// What the ladder says for one stalled lift.
#[derive(Debug, Clone, PartialEq)]
pub enum LadderCall {
    /// A stack lift with a plate left: Kotlin's ladder (one plate up or down, a rep-range shift, a swap).
    Kotlin(p::Recommendation),
    Fixed { rung: FixedRung, stall: usize, reason: String, confidence: Confidence },
}

/// A slot as the ladder reads it.
#[derive(Debug, Clone)]
pub struct LadderSlot<'a> {
    pub day_key: &'a str,
    pub exercise_id: &'a str,
    pub name: &'a str,
    pub unit: ExerciseUnit,
    pub reps_text: &'a str,
    pub cue: &'a str,
    /// `program_slot.original_exercise_id`: set when the slot already holds a swap.
    pub original_exercise_id: Option<&'a str>,
    pub swap_candidate_ids: &'a [String],
}

fn unilateral(d: &library::ExerciseDef) -> bool {
    d.default_reps.contains('/') || d.name.contains("Single") || d.name.contains("1-arm") || d.id.contains("single-leg")
}

/// The harder variation of a dumbbell lift in the pool: one arm or one leg at a time, the same
/// muscle, the same movement pattern first. `None` when the lift is already one-sided or the pool
/// has none (bench press, lateral raise).
pub fn harder_variation(exercise_id: &str) -> Option<&'static library::ExerciseDef> {
    let d = library::by_id(exercise_id)?;
    if unilateral(d) { return None; }
    let mut c: Vec<&library::ExerciseDef> = library::POOL.iter()
        .filter(|c| c.id != d.id && c.muscle == d.muscle && c.unit == ExerciseUnit::Dumbbell && unilateral(c) && !c.timed).collect();
    c.sort_by_key(|c| c.pattern() != d.pattern());
    c.first().copied()
}

/// The fixed-weight ladder (RS_SPEC 1.3), on Kotlin's stall count and gates: at 4 workouts without
/// a gain the first rung still open, at 6 the second, at 8 the third; a rung already taken
/// (the range at its last band, the slot on its harder variation or holding a cue) is skipped,
/// and with none open the lift waits on the gear advice. A stack lift with a plate left keeps
/// Kotlin's ladder. `None` when there is no stall (Kotlin's gates).
pub fn ladder(slot: &LadderSlot, history: &[Bout], restart_ms: Option<i64>, cutting: bool, gear: &Gear,
              t: &AdaptThresholds, gt: &GearThresholds) -> Option<LadderCall> {
    let read = p::stall_read(slot.unit, Some(history), restart_ms, t)?;
    if cutting && read.is_hold(t) { return None; }
    let confidence = if read.stall >= t.high_confidence_stall { Confidence::High } else { Confidence::Medium };
    let prev_max = read.bouts.last()?.sets.iter().filter(|s| s.is_working_strength_set()).filter_map(|s| s.weight_lb).reduce(f64::max)?;
    let load = owned_at_or_below(slot.unit, prev_max, gear).unwrap_or(prev_max);
    if slot.unit == ExerciseUnit::Weight || (slot.unit == ExerciseUnit::Plates && gear.next_up(slot.unit, load).is_some()) {
        let s = p::SlotSnap { exercise_id: slot.exercise_id.into(), name: slot.name.into(), unit: slot.unit, reps_text: slot.reps_text.into(), swap_candidate_ids: slot.swap_candidate_ids.to_vec() };
        let mut r = p::plateau_suggestion(slot.day_key, &s, &read.bouts, read.stall, confidence, gear.plate_lb, None, t.load_step_lb(p::WeightUnit::Lb), t);
        if let p::Recommendation::WeightChange(w) = &mut r {
            if slot.unit == ExerciseUnit::Plates {
                // Kotlin's plate rule on an owned load: whole plates, inside the stack.
                let to = gear.nearest(ExerciseUnit::Plates, w.target_weight_lb).unwrap_or(load);
                w.target_weight_lb = to;
                w.delta_lb = to - w.previous_max_lb;
                w.input_text = p::input_text_for(to, ExerciseUnit::Plates, gear.plate_lb);
            }
        }
        return Some(LadderCall::Kotlin(r));
    }
    let r0 = RepRange::parse(slot.reps_text);
    let suffix = p::per_side_suffix(slot.reps_text);
    let mut open = Vec::new();
    if let Some(r0) = r0 {
        if let Some(next) = band_seq(r0, gt).get(1) {
            open.push(FixedRung::Widen { from: slot.reps_text.into(), to: format!("{}{suffix}", range_text(*next)) });
        }
    }
    if slot.unit == ExerciseUnit::Dumbbell && slot.original_exercise_id.is_none() {
        if let Some(h) = harder_variation(slot.exercise_id) { open.push(FixedRung::Harder { to_id: h.id.into(), to_name: h.name.into() }); }
    }
    if slot.cue.trim().is_empty() { open.push(FixedRung::Tempo { cue: gt.tempo_cue.clone() }); }
    let level = if read.stall >= t.swap_after_stalled_bouts { 2 } else if read.stall >= t.rep_shift_after_stalled_bouts { 1 } else { 0 };
    let rung = if open.is_empty() { FixedRung::Gear } else { open[level.min(open.len() - 1)].clone() };
    let at = say_load(slot.unit, load, gear);
    let stall = read.stall;
    let reason = match &rung {
        FixedRung::Widen { to, .. } => format!("{} hasn't gained in {stall} sessions at {at}, the most it can use, so the range moves up to {to}", slot.name),
        FixedRung::Harder { to_name, .. } => format!("{} hasn't gained in {stall} sessions at {at}: {to_name}, one side at a time, is harder at the same weight", slot.name),
        FixedRung::Tempo { cue } => format!("{} hasn't gained in {stall} sessions at {at}: slower reps ({cue}) make the same weight harder", slot.name),
        FixedRung::Gear => format!("{} hasn't gained in {stall} sessions at {at}, and every way to make it harder is used", slot.name),
    };
    Some(LadderCall::Fixed { rung, stall, reason, confidence })
}

// ── Gear advice (RS_SPEC 2) ──────────────────────────────────────────────────

/// One lift as the advice reads it.
#[derive(Debug, Clone)]
pub struct AdviceLift<'a> {
    pub exercise_id: &'a str,
    pub name: &'a str,
    pub unit: ExerciseUnit,
    /// The lift's bouts, oldest first.
    pub bouts: &'a [Bout],
}

/// Where a lift stands against the gear.
#[derive(Debug, Clone, PartialEq)]
pub enum Standing {
    /// At the heaviest pair (or the last plate), every working set past [`GearThresholds::outgrown_reps`]
    /// reps-it-could-have-done, on the last two workouts. `reps` is the lowest such count.
    Outgrown { at_lb: f64, reps: i32, e1rm: f64 },
    /// Past it at a lighter pair, yet the next owned pair predicts too few reps.
    BetweenSizes { at_lb: f64, next_lb: f64, reps: i32, e1rm: f64 },
    Fits,
}

/// Where a lift stands (RS_SPEC 2). A dumbbell lift with a harder variation still open is not
/// outgrown: the ladder has that rung first.
pub fn standing(lift: &AdviceLift, gear: &Gear, gt: &GearThresholds) -> Standing {
    let recent: Vec<&Bout> = lift.bouts.iter().filter(|b| !b.skipped && b.counts_for_progression() && b.sets.iter().any(ProgSet::is_working_strength_set)).collect();
    if recent.len() < gt.outgrown_workouts || !matches!(lift.unit, ExerciseUnit::Dumbbell | ExerciseUnit::Plates) { return Standing::Fits; }
    let last = &recent[recent.len() - gt.outgrown_workouts..];
    let top = |b: &Bout| b.sets.iter().filter(|s| s.is_working_strength_set()).filter_map(|s| s.weight_lb).reduce(f64::max);
    let Some(at) = top(last[0]) else { return Standing::Fits };
    if !last.iter().all(|b| top(b).is_some_and(|w| (w - at).abs() < LOAD_EPS_LB)) || !gear.is_available(lift.unit, at) { return Standing::Fits; }
    let caps: Vec<i32> = last.iter().flat_map(|b| b.sets.iter().filter(|s| s.is_working_strength_set() && s.set_type.as_deref() != Some(p::SET_TYPE_WARMUP)).map(capacity)).collect();
    let reps = caps.iter().copied().min().unwrap_or(0);
    if reps < gt.outgrown_reps { return Standing::Fits; }
    let e1rm = epley(at, reps);
    match gear.next_up(lift.unit, at) {
        None => {
            if lift.unit == ExerciseUnit::Dumbbell && harder_variation(lift.exercise_id).is_some() { Standing::Fits }
            else { Standing::Outgrown { at_lb: at, reps, e1rm } }
        }
        Some(next) if lift.unit == ExerciseUnit::Dumbbell && predicted_reps(e1rm, next) < gt.between_sizes_reps =>
            Standing::BetweenSizes { at_lb: at, next_lb: next, reps, e1rm },
        Some(_) => Standing::Fits,
    }
}

/// The heaviest size sold above `above` (and under `below`) at which `e1rm` predicts a usable set.
pub fn heaviest_usable(e1rm: f64, above: f64, below: Option<f64>, gt: &GearThresholds) -> Option<f64> {
    gt.sizes_lb.iter().copied().filter(|s| *s > above + LOAD_EPS_LB && below.is_none_or(|b| *s < b - LOAD_EPS_LB))
        .filter(|s| predicted_reps(e1rm, *s) >= gt.usable_reps).reduce(f64::max)
}

/// The advice to buy more.
#[derive(Debug, Clone, PartialEq)]
pub struct GearAdvice {
    /// The pair to buy; `None` for the stack (it is a plate count, not a size to buy).
    pub size_lb: Option<f64>,
    /// Each lift behind it: name, the load it is at, its reps-it-could-have-done, and the reps
    /// predicted at the size.
    pub lifts: Vec<(String, f64, i32, Option<i32>)>,
    /// Dumbbell lifts that would not change.
    pub unchanged: Vec<String>,
    pub text: String,
}

/// RS_SPEC 2's advice: 3 or more lifts outgrown at the heaviest pair, else 3 or more between
/// sizes, else 3 or more stack lifts past 20 at the last plate. The size named is the heaviest sold
/// that every one of those lifts predicts 8 reps at.
pub fn gear_advice(lifts: &[AdviceLift], gear: &Gear, gt: &GearThresholds) -> Option<GearAdvice> {
    let st: Vec<(&AdviceLift, Standing)> = lifts.iter().map(|l| (l, standing(l, gear, gt))).collect();
    let pick = |f: &dyn Fn(&AdviceLift, &Standing) -> bool| -> Vec<(&AdviceLift, f64, i32, f64, Option<f64>)> {
        st.iter().filter(|(l, s)| f(l, s)).filter_map(|(l, s)| match s {
            Standing::Outgrown { at_lb, reps, e1rm } => Some((*l, *at_lb, *reps, *e1rm, None)),
            Standing::BetweenSizes { at_lb, next_lb, reps, e1rm } => Some((*l, *at_lb, *reps, *e1rm, Some(*next_lb))),
            Standing::Fits => None,
        }).collect()
    };
    let unchanged = |behind: &[(&AdviceLift, f64, i32, f64, Option<f64>)]| -> Vec<String> {
        lifts.iter().filter(|l| l.unit == ExerciseUnit::Dumbbell && !behind.iter().any(|b| b.0.exercise_id == l.exercise_id)).map(|l| l.name.to_string()).collect()
    };
    let n_words = |n: usize| match n { 3 => "Three".to_string(), 4 => "Four".into(), 5 => "Five".into(), n => n.to_string() };
    let list = |behind: &[(&AdviceLift, f64, i32, f64, Option<f64>)], plates: bool| behind.iter()
        .map(|(l, at, r, _, _)| format!("{} ({}, {r} reps)", l.name, if plates { say_load(ExerciseUnit::Plates, *at, gear) } else { format!("{} lb", trim_decimal(*at)) }))
        .collect::<Vec<_>>().join(", ");
    for between in [false, true] {
        let behind = pick(&|l, s| l.unit == ExerciseUnit::Dumbbell && matches!(s, Standing::BetweenSizes { .. }) == between);
        if behind.len() < gt.advice_min_lifts { continue; }
        let at = behind.iter().map(|b| b.1).fold(f64::INFINITY, f64::min);
        let size = behind.iter().map(|b| heaviest_usable(b.3, at, b.4, gt)).collect::<Option<Vec<f64>>>()
            .and_then(|v| v.into_iter().reduce(f64::min));
        let Some(size) = size else { continue };
        let out: Vec<(String, f64, i32, Option<i32>)> = behind.iter().map(|b| (b.0.name.to_string(), b.1, b.2, Some(predicted_reps(b.3, size)))).collect();
        let still = unchanged(&behind);
        let sz = trim_decimal(size);
        let mut text = format!("Buy {sz} lb dumbbells. {} lifts are past {} reps {}: {}. With {sz}s: {}.",
            n_words(behind.len()), gt.outgrown_reps,
            if between { "at a pair your next one is too heavy for".to_string() } else { format!("at {} lb", trim_decimal(at)) },
            list(&behind, false),
            out.iter().map(|(n, _, _, r)| format!("{n} about {} reps", r.unwrap_or(0))).collect::<Vec<_>>().join(", "));
        if !still.is_empty() { text.push_str(&format!(" {} would not change.", still.join(", "))); }
        return Some(GearAdvice { size_lb: Some(size), lifts: out, unchanged: still, text });
    }
    let stack = pick(&|l, s| l.unit == ExerciseUnit::Plates && matches!(s, Standing::Outgrown { .. }));
    if stack.len() >= gt.advice_min_lifts {
        let out = stack.iter().map(|b| (b.0.name.to_string(), b.1, b.2, None)).collect();
        let text = format!("The stack is outgrown. {} lifts are past {} reps at the last plate: {}.", n_words(stack.len()), gt.outgrown_reps, list(&stack, true));
        return Some(GearAdvice { size_lb: None, lifts: out, unchanged: Vec::new(), text });
    }
    None
}

#[cfg(test)]
mod tests;

//! One mode on the owner's gear (new; RS_SPEC 1.3 "What changes in Avex RS" and 2).
//!
//! The Kotlin pass ([`super::planner`]) runs as it is, with one part replaced: the plateau ladder.
//! A lift that cannot move by load (a dumbbell lift, or a stack lift at the stack's last plate)
//! climbs [`crate::coach::ladder`]'s fixed-weight rungs instead of Kotlin's "drop 10%" / "8 to 10
//! reps" / swap: widen the range (`band_up`, written to `program_slot.reps`), a harder variation
//! from the pool (`harder_variant`, `program_slot.exercise_id` with `original_exercise_id`), slower
//! reps (`tempo`, `program_slot.cue`), and with none open, nothing (the lift counts toward the gear
//! advice). A stack lift with a plate left keeps Kotlin's ladder on whole plates. Nothing the pass
//! writes names a load: loads come from [`crate::coach::plan_lift`] on the gear, workout by workout.
//!
//! Every call that survives is applied by the store; there is no proposal, no trust to earn.

use super::planner::{self, LadderCall, PassInputs, PassResult};
use super::Snapshot;
use crate::coach::{self, AdviceLift, GearAdvice, GearThresholds, LadderSlot};
use crate::gear::Gear;
use crate::library::ExerciseUnit;
use crate::progression::{last_return_from_layoff_ms, AdaptThresholds, BlockPhase};
use std::collections::{BTreeMap, BTreeSet};

/// What a slot holds besides what Kotlin's snapshot carries.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct SlotExtra {
    pub cue: String,
    pub original_exercise_id: Option<String>,
}

/// The gear ladder: every program lift's call, first program day first, as Kotlin reads them.
pub fn gear_ladder(s: &Snapshot, t: &AdaptThresholds, phase: Option<BlockPhase>, gear: &Gear, gt: &GearThresholds,
                   extras: &BTreeMap<String, SlotExtra>) -> Vec<LadderCall> {
    if phase == Some(BlockPhase::Deload) { return Vec::new(); }
    let starts: Vec<i64> = s.sessions.iter().map(|x| x.started_at).collect();
    let restart = last_return_from_layoff_ms(&starts, super::offset_ms(&s.tz, s.now_ms));
    let cutting = s.cutting();
    let mut seen = BTreeSet::new();
    let mut out = Vec::new();
    let none = SlotExtra::default();
    for day in &s.program {
        for sl in &day.slots {
            if !seen.insert(sl.exercise_id.clone()) { continue; }
            let x = extras.get(&sl.exercise_id).unwrap_or(&none);
            let ls = LadderSlot {
                day_key: &day.day_key, exercise_id: &sl.exercise_id, name: &sl.name, unit: sl.unit, reps_text: &sl.reps_text,
                cue: &x.cue, original_exercise_id: x.original_exercise_id.as_deref(), swap_candidate_ids: &sl.swap_candidate_ids,
            };
            let history = s.history.get(&sl.exercise_id).map(Vec::as_slice).unwrap_or(&[]);
            match coach::ladder(&ls, history, restart, cutting, gear, t, gt) {
                Some(coach::LadderCall::Kotlin(r)) => out.push(LadderCall::Kotlin(r)),
                Some(coach::LadderCall::Fixed { rung, reason, .. }) => out.push(LadderCall::Fixed {
                    exercise_id: sl.exercise_id.clone(), name: sl.name.clone(), day_key: day.day_key.clone(), rung, reason,
                }),
                None => {}
            }
        }
    }
    out
}

/// The weekly pass on the gear: Kotlin's planner with [`gear_ladder`].
pub fn run(s: &Snapshot, inputs: &PassInputs, t: &AdaptThresholds, gear: &Gear, gt: &GearThresholds, extras: &BTreeMap<String, SlotExtra>) -> PassResult {
    planner::evaluate_with(s, inputs, t, &|s, t, phase| gear_ladder(s, t, phase, gear, gt, extras))
}

/// The standing gear advice over the program's lifts ([`coach::gear_advice`]).
pub fn advice(s: &Snapshot, gear: &Gear, gt: &GearThresholds) -> Option<GearAdvice> {
    let mut seen = BTreeSet::new();
    let lifts: Vec<AdviceLift> = s.program.iter().flat_map(|d| &d.slots)
        .filter(|sl| matches!(sl.unit, ExerciseUnit::Dumbbell | ExerciseUnit::Plates) && seen.insert(sl.exercise_id.clone()))
        .map(|sl| AdviceLift { exercise_id: &sl.exercise_id, name: &sl.name, unit: sl.unit, bouts: s.history.get(&sl.exercise_id).map(Vec::as_slice).unwrap_or(&[]) })
        .collect();
    coach::gear_advice(&lifts, gear, gt)
}

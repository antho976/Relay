//! Kotlin `domain/coach/AutoCoachPlanner.kt`, ported as it is: the weekly pass as a pure function of
//! the snapshot and the pass inputs. Priorities: the baseline and break holds; the block's deload
//! week; a fatigue deload (which replaces everything); then put-backs, stall-triggered structure
//! (swap before rep shift), and volume ±1; at most two changes (one for a beginner).
//!
//! One seam is new: the plateau ladder is a parameter ([`Ladder`]). [`kotlin_ladder`] is Kotlin's
//! (what parity runs); [`super::gearpass`] passes the owner's gear ladder, whose rungs for a lift
//! at a fixed weight are new change types. Everything around the ladder is Kotlin's either way.
//!
//! Gone with the trust ladder (one mode): Kotlin's `CoachPassInputs.changesPerWeek`. Kotlin passes
//! null for an unproven coach and the cap is then the experience cap, which is what this port
//! always does (see [`cap_for`]).

use super::fatigue::{self, FatigueAssessment};
use super::{average, calendar_days, deload_week_end_ms, monday_start_ms, Snapshot};
use crate::coach::FixedRung;
use crate::library::{self, MuscleGroup};
use crate::progression::{best_working_e1rm, AdaptThresholds, BlockPhase, Recommendation};
use std::collections::{BTreeMap, BTreeSet};

/// Kotlin `MIN_SESSIONS`.
pub const MIN_SESSIONS: usize = 4;
/// Kotlin `LEARNING_HOLD_PREFIX`.
pub const LEARNING_HOLD_PREFIX: &str = "Still building your baseline";
/// Kotlin `GAP_HOLD_DAYS`.
pub const GAP_HOLD_DAYS: i64 = 14;
/// Kotlin `VOLUME_DRIFT_CAP`: net coach-driven sets per muscle, either way.
pub const VOLUME_DRIFT_CAP: i32 = 2;
/// Kotlin `MAX_SLOT_SETS`.
pub const MAX_SLOT_SETS: i32 = 5;
/// Kotlin `SKIP_DOWNSIZE_COUNT`: skipped this often in the last four bouts drops a set.
pub const SKIP_DOWNSIZE_COUNT: usize = 3;
/// Kotlin `RECENT_GROWTH_BOUTS`.
pub const RECENT_GROWTH_BOUTS: usize = 8;

/// Kotlin `CoachPassStatus` (ERROR is the store's, never the planner's).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PassStatus { Shadow, Hold }

/// Kotlin `ShadowDecision`: one change, its reason, and what applying it needs.
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Decision {
    /// Kotlin's `deload`, `swap`, `rep_shift`, `volume_up`, `volume_down`, `revert`; Avex RS adds
    /// `band_up`, `harder_variant`, `tempo` (the fixed-weight rungs) and `gear_advice`.
    pub kind: String,
    /// A library id, or `week`.
    pub target_key: String,
    pub target_name: String,
    pub summary: String,
    pub reason: String,
    pub day_key: String,
    /// swap / harder_variant: the new id; rep_shift / band_up: the new range; tempo: the cue;
    /// volume: the new set count; revert: the change's id.
    pub payload: Option<String>,
}

impl Decision {
    fn new(kind: &str, target_key: &str, target_name: &str, summary: String, reason: String, day_key: &str, payload: Option<String>) -> Decision {
        Decision { kind: kind.into(), target_key: target_key.into(), target_name: target_name.into(), summary, reason, day_key: day_key.into(), payload }
    }
}

/// Kotlin `CoachPassResult`, with the fatigue reading the pass took (the report shows it).
#[derive(Debug, Clone, PartialEq)]
pub struct PassResult {
    pub status: PassStatus,
    pub hold_reason: Option<String>,
    pub decisions: Vec<Decision>,
}

/// Kotlin `CoachPassInputs` without `changesPerWeek` (one mode).
#[derive(Debug, Clone, Default)]
pub struct PassInputs {
    pub experience: String,
    /// Last week's session target (days a week).
    pub sessions_target: usize,
    /// Slots the owner keeps as they are: the coach never touches them.
    pub locked_exercise_ids: BTreeSet<String>,
    /// Muscles with a volume change still inside its watch window.
    pub volume_locked_muscles: BTreeSet<MuscleGroup>,
    /// Net applied coach volume per muscle ([`super::watch::volume_bias`]).
    pub volume_net_by_muscle: BTreeMap<MuscleGroup, i32>,
    /// Put-backs of failed changes, first in line.
    pub revert_proposals: Vec<Decision>,
    /// "type:target:payload" of structural changes the owner undid last.
    pub declined_structural: BTreeSet<String>,
    pub block_phase: Option<BlockPhase>,
    /// Avex RS: the Peak week takes no set away. Kotlin's did, for the test week its block ended
    /// on; RS has no test week, its block runs for everyone, and nothing gave the set back, so a
    /// main lift lost one every five weeks. Off, the pass is Kotlin's.
    pub peak_keeps_sets: bool,
}

/// One stalled lift as the ladder reads it.
#[derive(Debug, Clone, PartialEq)]
pub enum LadderCall {
    /// Kotlin's: a weight change (counted as a stall, no change), a rep shift or a swap.
    Kotlin(Recommendation),
    /// The owner's gear: a fixed-weight rung ([`crate::coach::ladder`]).
    Fixed { exercise_id: String, name: String, day_key: String, rung: FixedRung, reason: String },
}

impl LadderCall {
    pub fn exercise_id(&self) -> &str {
        match self {
            LadderCall::Kotlin(Recommendation::WeightChange(w)) => &w.exercise_id,
            LadderCall::Kotlin(Recommendation::RepRangeShift(r)) => &r.exercise_id,
            LadderCall::Kotlin(Recommendation::VariationSwap(v)) => &v.exercise_id,
            LadderCall::Fixed { exercise_id, .. } => exercise_id,
        }
    }
}

/// The plateau ladder the pass reads: every stalled lift's call, first program day first.
pub type Ladder<'a> = &'a dyn Fn(&Snapshot, &AdaptThresholds, Option<BlockPhase>) -> Vec<LadderCall>;

/// Kotlin's ladder (`ProgressionAdvisor.evaluate`).
pub fn kotlin_ladder(s: &Snapshot, t: &AdaptThresholds, phase: Option<BlockPhase>) -> Vec<LadderCall> {
    s.ladder(t, phase).into_iter().map(LadderCall::Kotlin).collect()
}

/// Kotlin `isLearningHold`.
pub fn is_learning_hold(reason: Option<&str>) -> bool {
    reason.is_some_and(|r| r.starts_with(LEARNING_HOLD_PREFIX) || r.starts_with("Still learning your baseline"))
}

/// The change cap: Kotlin's experience cap (`changesPerWeek` null).
pub fn cap_for(experience: &str) -> usize { if experience == "beginner" { 1 } else { 2 } }

fn hold(reason: String) -> PassResult { PassResult { status: PassStatus::Hold, hold_reason: Some(reason), decisions: Vec::new() } }

/// Kotlin `AutoCoachPlanner.evaluate`.
pub fn evaluate(s: &Snapshot, inputs: &PassInputs, t: &AdaptThresholds) -> PassResult {
    evaluate_with(s, inputs, t, &kotlin_ladder)
}

/// Kotlin `AutoCoachPlanner.evaluate` with the ladder given.
pub fn evaluate_with(s: &Snapshot, inputs: &PassInputs, t: &AdaptThresholds, ladder: Ladder) -> PassResult {
    if s.sessions.len() < MIN_SESSIONS {
        return hold(format!("{LEARNING_HOLD_PREFIX}. {} of {MIN_SESSIONS} sessions logged; the weekly calls start at {MIN_SESSIONS}.", s.sessions.len()));
    }
    let last = s.sessions.iter().map(|x| x.started_at).max().unwrap_or(s.now_ms);
    if calendar_days(last, s.now_ms, &s.tz) >= GAP_HOLD_DAYS {
        return hold("First week back after a break. Run the plan as it is and ease in; changes resume once there's fresh data.".into());
    }
    if inputs.block_phase == Some(BlockPhase::Deload) { return block_deload_pass(s); }
    let fatigue = fatigue::fatigue(s, t);
    if let Some(d) = fatigue::suggestion_from(fatigue.as_ref(), t) {
        return PassResult { status: PassStatus::Shadow, hold_reason: None, decisions: vec![deload_decision(d.reason)] };
    }
    let calls = ladder(s, t, inputs.block_phase);
    let stalled: BTreeSet<String> = calls.iter().map(|c| c.exercise_id().to_string()).collect();
    let mut slot_day: BTreeMap<&str, &str> = BTreeMap::new();
    for d in &s.program {
        for sl in &d.slots { slot_day.entry(sl.exercise_id.as_str()).or_insert(d.day_key.as_str()); }
    }
    let mut structural: Vec<(u8, Decision)> = Vec::new();
    if inputs.block_phase != Some(BlockPhase::Peak) {
        for c in &calls {
            let id = c.exercise_id();
            if inputs.locked_exercise_ids.contains(id) { continue; }
            let declined = |kind: &str, payload: &str| inputs.declined_structural.contains(&format!("{kind}:{id}:{payload}"));
            let day = slot_day.get(id).copied().unwrap_or("");
            match c {
                LadderCall::Kotlin(Recommendation::VariationSwap(v)) => {
                    let Some(to) = v.candidate_ids.first() else { continue };
                    if declined("swap", to) { continue; }
                    let to_name = exercise_name(to);
                    structural.push((0, Decision::new("swap", id, &v.exercise_name, format!("Rotate {} → {to_name}", v.exercise_name), v.reason.clone(), day, Some(to.clone()))));
                }
                LadderCall::Kotlin(Recommendation::RepRangeShift(r)) => {
                    if declined("rep_shift", &r.to_reps) { continue; }
                    let day = if r.day_key.is_empty() { day } else { r.day_key.as_str() };
                    structural.push((1, Decision::new("rep_shift", id, &r.exercise_name,
                        format!("Shift {} from {} to {} reps", r.exercise_name, r.from_reps, r.to_reps), r.reason.clone(), day, Some(r.to_reps.clone()))));
                }
                LadderCall::Kotlin(Recommendation::WeightChange(_)) => {}
                LadderCall::Fixed { name, day_key, rung, reason, .. } => {
                    let day = if day_key.is_empty() { day } else { day_key.as_str() };
                    match rung {
                        FixedRung::Harder { to_id, to_name } => {
                            if declined("harder_variant", to_id) { continue; }
                            structural.push((0, Decision::new("harder_variant", id, name, format!("Rotate {name} → {to_name}"), reason.clone(), day, Some(to_id.clone()))));
                        }
                        FixedRung::Widen { from, to } => {
                            if declined("band_up", to) { continue; }
                            structural.push((1, Decision::new("band_up", id, name, format!("Widen {name} from {from} to {to} reps"), reason.clone(), day, Some(to.clone()))));
                        }
                        FixedRung::Tempo { cue } => {
                            if declined("tempo", cue) { continue; }
                            structural.push((1, Decision::new("tempo", id, name, format!("Slow {name} down: {cue}"), reason.clone(), day, Some(cue.clone()))));
                        }
                        FixedRung::Gear => {}
                    }
                }
            }
        }
    }
    structural.sort_by_key(|(p, _)| *p);
    let volume = volume_decisions(s, inputs, &stalled, fatigue.as_ref(), t);
    let candidates: Vec<Decision> = inputs.revert_proposals.iter().cloned().chain(structural.into_iter().map(|(_, d)| d)).chain(volume).collect();
    let tracked = tracked_lift_ids(s, t).len();
    if candidates.is_empty() {
        let building = fatigue.as_ref().is_some_and(|f| f.score >= t.deload_score_threshold - t.consolidate_band_points && f.score < t.deload_score_threshold);
        return hold(if building {
            let f = fatigue.as_ref().expect("building has a reading");
            format!("Fatigue is at {} of {}. Make this a consolidation week: hold your working weights, chase the top of each rep range, \
                and bank some sleep. That usually heads off a forced deload{}.", f.score, t.deload_score_threshold,
                f.drivers.first().map_or(String::new(), |d| format!(" ({d})")))
        } else if tracked == 0 {
            "Not enough lift history to judge progress yet. Keep logging and the weekly calls will start.".into()
        } else if tracked == 1 {
            "Your one tracked lift is progressing or too fresh to judge. The plan is working.".into()
        } else {
            format!("All {tracked} tracked lifts are progressing or too fresh to judge. The plan is working.")
        });
    }
    let cap = cap_for(&inputs.experience);
    PassResult { status: PassStatus::Shadow, hold_reason: None, decisions: candidates.into_iter().take(cap).collect() }
}

/// The deload call (Kotlin's wording).
pub fn deload_decision(reason: String) -> Decision {
    Decision::new("deload", "week", "Whole week", "Run a deload week: lighter volume across the board".into(), reason, "", None)
}

/// A library name: the pool, else Kotlin's name tables, else the id.
pub fn exercise_name(id: &str) -> String {
    library::by_id(id).map(|d| d.name.to_string()).or_else(|| library::display_name(id).map(str::to_string)).unwrap_or_else(|| id.to_string())
}

/// Kotlin `blockDeloadPass`.
fn block_deload_pass(s: &Snapshot) -> PassResult {
    let running = s.last_deload_applied_ms.is_some_and(|at| s.now_ms < deload_week_end_ms(at, &s.tz));
    if running {
        return hold("Deload week of your block. Loads and volume are already down, so run it as written, \
            sleep, and the next block starts from a fresh baseline.".into());
    }
    PassResult { status: PassStatus::Shadow, hold_reason: None, decisions: vec![deload_decision(
        "Scheduled deload: the block's build weeks are done, and this is the week that turns them into adaptation.".into())] }
}

/// Kotlin `recentSkips`: skips in the last four bouts, `None` under four.
pub fn recent_skips(s: &Snapshot, id: &str) -> Option<usize> {
    let h = s.history.get(id)?;
    if h.len() < 4 { return None; }
    Some(h[h.len() - 4..].iter().filter(|b| b.skipped).count())
}

fn chronically_skipped(s: &Snapshot, id: &str) -> bool { recent_skips(s, id).unwrap_or(0) >= SKIP_DOWNSIZE_COUNT }

/// Kotlin `trackedLiftIds`: lifts with more than `plateauMinBouts` non-skipped weighted bouts.
pub fn tracked_lift_ids(s: &Snapshot, t: &AdaptThresholds) -> BTreeSet<String> {
    s.history.iter().filter(|(_, b)| b.iter().filter(|b| !b.skipped && b.sets.iter().any(|x| x.is_working_strength_set())).count() > t.plateau_min_bouts)
        .map(|(k, _)| k.clone()).collect()
}

/// Kotlin `muscleGrowth`: the average recent e1RM ratio over a muscle's tracked lifts.
fn muscle_growth(s: &Snapshot, ids: &[String]) -> f64 {
    let ratios: Vec<f64> = ids.iter().filter_map(|id| {
        let bouts: Vec<_> = s.history.get(id).map(|h| h.iter().filter(|b| !b.skipped).collect()).unwrap_or_default();
        let series: Vec<f64> = bouts[bouts.len().saturating_sub(RECENT_GROWTH_BOUTS)..].iter().filter_map(|b| best_working_e1rm(&b.sets)).collect();
        if series.len() < 2 { return None; }
        let first = series[0];
        if first <= 0.0 { None } else { Some(series[series.len() - 1] / first) }
    }).collect();
    if ratios.is_empty() { 1.0 } else { average(ratios) }
}

/// The first maximal element, as Kotlin's `maxByOrNull`.
fn first_max_by<T, K: PartialOrd>(items: impl IntoIterator<Item = T>, key: impl Fn(&T) -> K) -> Option<T> {
    let mut best: Option<(T, K)> = None;
    for x in items {
        let k = key(&x);
        if best.as_ref().is_none_or(|(_, bk)| k > *bk) { best = Some((x, k)); }
    }
    best.map(|(x, _)| x)
}

/// Kotlin `volumeDecisions`.
fn volume_decisions(s: &Snapshot, inputs: &PassInputs, stalled: &BTreeSet<String>, fatigue: Option<&FatigueAssessment>, t: &AdaptThresholds) -> Vec<Decision> {
    let mut out = Vec::new();
    let slots: Vec<(&str, &super::SlotSnap)> = s.program.iter().flat_map(|d| d.slots.iter().map(move |sl| (d.day_key.as_str(), sl))).collect();
    let tracked_ids = tracked_lift_ids(s, t);
    let net = |m: MuscleGroup| inputs.volume_net_by_muscle.get(&m).copied().unwrap_or(0);

    let skipped = first_max_by(slots.iter().filter_map(|(day, sl)| {
        if inputs.locked_exercise_ids.contains(&sl.exercise_id) || sl.target_sets <= 2 { return None; }
        if net(sl.muscle) <= -VOLUME_DRIFT_CAP || inputs.volume_locked_muscles.contains(&sl.muscle) { return None; }
        let skips = recent_skips(s, &sl.exercise_id)?;
        (skips >= SKIP_DOWNSIZE_COUNT).then_some((*day, *sl, skips))
    }), |x| x.2);
    if let Some((day, sl, skips)) = skipped {
        out.push(Decision::new("volume_down", &sl.exercise_id, &sl.name,
            format!("Drop a set from {} ({} → {})", sl.name, sl.target_sets, sl.target_sets - 1),
            format!("Skipped {skips} of the last 4 times. A plan you'll actually finish beats a bigger one you won't."),
            day, Some((sl.target_sets - 1).to_string())));
    }

    let phase_delta = inputs.block_phase.map(volume_delta);
    if phase_delta.is_some_and(|d| d < 0) && skipped.is_none() && !inputs.peak_keeps_sets {
        let pick = first_max_by(slots.iter().filter(|(_, sl)| {
            !inputs.locked_exercise_ids.contains(&sl.exercise_id) && sl.target_sets > 2 && !inputs.volume_locked_muscles.contains(&sl.muscle)
                && net(sl.muscle) > -VOLUME_DRIFT_CAP
        }), |x| x.1.target_sets);
        if let Some((day, sl)) = pick {
            out.push(Decision::new("volume_down", &sl.exercise_id, &sl.name,
                format!("Drop a set from {} ({} → {})", sl.name, sl.target_sets, sl.target_sets - 1),
                "Peak week of your block: one set less so you arrive at the test fresh. The strength is built; this week measures it.".into(),
                day, Some((sl.target_sets - 1).to_string())));
        }
    }

    let phase_allows = phase_delta.is_none_or(|d| d > 0);
    let fresh = phase_allows && fatigue.is_none_or(|f| f.score < t.deload_score_threshold - t.consolidate_band_points);
    let this_monday = monday_start_ms(s.now_ms, &s.tz);
    let last_monday = monday_start_ms(this_monday - 1, &s.tz);
    let week_sessions = s.sessions.iter().filter(|x| x.finished_at.is_some() && !x.is_untracked && x.started_at >= last_monday && x.started_at < this_monday).count();
    if fresh && inputs.sessions_target > 0 && week_sessions >= inputs.sessions_target {
        // groupBy keeps the first appearance order of each muscle.
        let mut by_muscle: Vec<(MuscleGroup, Vec<(&str, &super::SlotSnap)>)> = Vec::new();
        for (d, sl) in &slots {
            match by_muscle.iter_mut().find(|(m, _)| *m == sl.muscle) {
                Some((_, v)) => v.push((d, sl)),
                None => by_muscle.push((sl.muscle, vec![(d, sl)])),
            }
        }
        let mut best: Option<(MuscleGroup, &str, &super::SlotSnap, usize, f64)> = None;
        for (muscle, ms) in &by_muscle {
            if inputs.volume_locked_muscles.contains(muscle) || s.held_muscles.contains(muscle) || net(*muscle) >= VOLUME_DRIFT_CAP { continue; }
            let tracked: Vec<String> = ms.iter().map(|(_, sl)| sl.exercise_id.clone()).filter(|id| tracked_ids.contains(id)).collect();
            if tracked.is_empty() || tracked.iter().any(|id| stalled.contains(id)) { continue; }
            let mut pick: Option<(&str, &super::SlotSnap)> = None;
            for (d, sl) in ms {
                if inputs.locked_exercise_ids.contains(&sl.exercise_id) || sl.target_sets >= MAX_SLOT_SETS || chronically_skipped(s, &sl.exercise_id) { continue; }
                if pick.is_none_or(|(_, p)| sl.target_sets < p.target_sets) { pick = Some((d, sl)); }
            }
            let Some((day, sl)) = pick else { continue };
            let cand = (*muscle, day, sl, tracked.len(), muscle_growth(s, &tracked));
            let better = match &best {
                None => true,
                Some(b) => cand.4.total_cmp(&b.4).then((b.3).cmp(&cand.3)).then(cand.0.cmp(&b.0)).is_lt(),
            };
            if better { best = Some(cand); }
        }
        if let Some((muscle, day, sl, _, _)) = best {
            out.push(Decision::new("volume_up", &sl.exercise_id, &sl.name,
                format!("Add a set to {} ({} → {})", sl.name, sl.target_sets, sl.target_sets + 1),
                format!("{} is responding but is your slowest-climbing muscle right now. An extra set puts the work on the lagging area \
                    while recovery is fresh and last week hit the target.", muscle.display_name()),
                day, Some((sl.target_sets + 1).to_string())));
        }
    }
    out
}

/// Kotlin `BlockPhase.volumeDelta`.
pub fn volume_delta(p: BlockPhase) -> i32 {
    match p { BlockPhase::Accumulate => 1, BlockPhase::Intensify => 0, BlockPhase::Peak => -1, BlockPhase::Deload => -2 }
}

// Ported from the Kotlin test domain/coach/AutoCoachPlannerTest.kt: 24 of 25 ported.
// Skipped: beginnerCapHolds_evenWhenTheTrustLadderReportsItsBaseTwo (it passes Kotlin's
// `changesPerWeek`, which the Rust port does not have: the cap is always the experience cap, and
// the rest of the test is beginnerIsCappedAtOneDecision_intermediateGetsTwo).
// Fixtures pin "now" to day 60 (a Monday, 00:00 UTC), as the Kotlin ones do.

use super::super::planner::{self, Decision, PassInputs, PassResult, PassStatus};
use super::super::*;
use crate::library::{ExerciseUnit, MuscleGroup};
use crate::progression::{AdaptThresholds, BlockPhase, Bout, EffortRating, ProgSet};
use jiff::tz::TimeZone;
use std::collections::{BTreeMap, BTreeSet};

const DAY: i64 = DAY_MS;
const NOW: i64 = 60 * DAY;

fn session(start_day: i64) -> SessionSnap {
    SessionSnap { started_at: start_day * DAY, finished_at: Some(start_day * DAY + 3_600_000), total_volume_lb: Some(1000.0),
        session_type: "normal".into(), ..Default::default() }
}

/// 8 sessions across days 34-57: passes the planner's baseline + gap gates.
fn base_sessions() -> Vec<SessionSnap> { (0..8).map(|i| session(34 + i * 3)).collect() }

fn set(weight: f64) -> ProgSet { ProgSet::new(Some(weight), 8) }

fn bout(start_day: i64, weight: f64) -> Bout { Bout::new(start_day * DAY, Some(EffortRating::JustRight), vec![set(weight)]) }
fn skipped(start_day: i64, weight: f64) -> Bout { Bout { skipped: true, ..bout(start_day, weight) } }

/// stall = n: a first bout then n more with zero e1RM improvement.
fn stalled_bouts(n: i64) -> Vec<Bout> { (0..=n).map(|i| bout(38 + i * 2, 45.0)).collect() }

/// Linearly progressing bouts: what a working beginner plan looks like.
fn progressing_bouts(n: i64) -> Vec<Bout> { (0..=n).map(|i| bout(38 + i * 2, 45.0 + i as f64 * 5.0)).collect() }

/// Progressing bouts at a chosen per-bout step: a small step is "slow but climbing", not stalled.
fn progressing(step_weight: f64, start_weight: f64, n: i64) -> Vec<Bout> {
    (0..=n).map(|i| bout(38 + i * 2, start_weight + i as f64 * step_weight)).collect()
}

fn slot(id: &str) -> SlotSnap {
    SlotSnap { exercise_id: id.into(), name: format!("Lift {id}"), muscle: MuscleGroup::Chest, unit: ExerciseUnit::Dumbbell, target_sets: 3,
        reps_text: "8-10".into(), swap_candidate_ids: vec!["alt-1".into(), "alt-2".into()] }
}

/// The history in the order given, one slot per key (Kotlin's `history.keys.map { slot(it) }`),
/// [`base_sessions`] and nothing else.
fn snapshot(history: Vec<(&str, Vec<Bout>)>) -> Snapshot {
    let mut s = Snapshot::new(NOW, TimeZone::UTC);
    s.program = vec![DaySnap { day_key: "upper-a".into(), name: "Upper A".into(), slots: history.iter().map(|(k, _)| slot(k)).collect() }];
    s.sessions = base_sessions();
    s.history = history.into_iter().map(|(k, v)| (k.to_string(), v)).collect::<BTreeMap<_, _>>();
    s
}

/// Six short nights (6h, under the 6.5h ceiling) inside the deload window: the sleep-debt driver (+2).
fn short_nights() -> Vec<(i64, i32)> { (0..6).map(|i| (NOW - (1 + i) * DAY, 360)).collect() }

fn sore_cardio() -> Vec<CardioSnap> {
    vec![CardioSnap { date: NOW - 2 * DAY, kind: "rest".into(), duration_min: 0, rest_reason: Some("sore".into()), ..Default::default() }]
}

fn inputs(experience: &str, target: usize) -> PassInputs { PassInputs { experience: experience.into(), sessions_target: target, ..Default::default() } }
fn beginner(target: usize) -> PassInputs { inputs("beginner", target) }

/// [`base_sessions`] plus one session inside the current ISO week: what the volume_up adherence gate
/// actually counts (see the Kotlin comment: day 60 is itself a Monday 00:00 UTC).
fn sessions_meeting_this_weeks_target() -> Vec<SessionSnap> { let mut v = base_sessions(); v.push(session(60)); v }

fn eval(s: &Snapshot, i: &PassInputs) -> PassResult { planner::evaluate(s, i, &AdaptThresholds::default()) }

fn kinds(r: &PassResult) -> Vec<&str> { r.decisions.iter().map(|d| d.kind.as_str()).collect() }
fn single(r: &PassResult) -> &Decision { assert_eq!(r.decisions.len(), 1, "{:?}", r.decisions); &r.decisions[0] }

// ── Hold semantics ──

#[test]
fn cold_start_few_sessions_holds_with_explanation() {
    let s = Snapshot { sessions: base_sessions()[..3].to_vec(), ..snapshot(vec![]) };
    let r = eval(&s, &beginner(0));
    assert_eq!(r.status, PassStatus::Hold);
    assert!(r.hold_reason.as_deref().unwrap().contains("baseline"), "reason should mention the baseline: {:?}", r.hold_reason);
}

#[test]
fn long_training_gap_holds_with_ease_back_reason() {
    // 8 sessions, but the last one was 20 days ago.
    let old = (0..8).map(|i| session(16 + i * 3)).collect();
    let r = eval(&Snapshot { sessions: old, ..snapshot(vec![]) }, &beginner(0));
    assert_eq!(r.status, PassStatus::Hold);
    assert!(r.hold_reason.as_deref().unwrap().contains("break"), "reason should mention the break: {:?}", r.hold_reason);
}

#[test]
fn everything_progressing_holds_and_says_the_plan_is_working() {
    let r = eval(&snapshot(vec![("ua1", progressing_bouts(8))]), &beginner(0));
    assert_eq!(r.status, PassStatus::Hold);
    assert!(r.hold_reason.as_deref().unwrap().contains("working"), "reason should explain the hold: {:?}", r.hold_reason);
}

// ── Proposed decisions ──

#[test]
fn deload_supersedes_everything_single_deload_decision() {
    // DeloadAdvisor needs >=5 points: effort inflation (+2), sleep debt (+2), sore cardio (+1).
    let brutal = (0..=8).map(|i| Bout::new((48 + i) * DAY, Some(EffortRating::Brutal), vec![set(45.0)])).collect();
    let mut s = snapshot(vec![("ua1", brutal)]);
    s.cardio = sore_cardio();
    s.health.sleep_nights = short_nights();
    let r = eval(&s, &beginner(0));
    assert_eq!(r.status, PassStatus::Shadow);
    assert_eq!(kinds(&r), ["deload"]);
}

#[test]
fn stalled_lift_surfaces_a_swap_with_replacement_payload() {
    let r = eval(&snapshot(vec![("ua1", stalled_bouts(8))]), &beginner(0));
    assert_eq!(r.status, PassStatus::Shadow);
    let d = single(&r);
    assert_eq!(d.kind, "swap");
    assert_eq!(d.payload.as_deref(), Some("alt-1"));
    assert_eq!(d.day_key, "upper-a");
    assert!(!d.reason.trim().is_empty());
}

#[test]
fn beginner_is_capped_at_one_decision_intermediate_gets_two() {
    let history = || snapshot(vec![("ua1", stalled_bouts(8)), ("ua2", stalled_bouts(8))]);
    assert_eq!(eval(&history(), &beginner(0)).decisions.len(), 1);
    assert_eq!(eval(&history(), &inputs("intermediate", 0)).decisions.len(), 2);
}

// ── Phase 3: locks, volume, reverts ──

#[test]
fn coach_locked_slot_is_never_targeted() {
    let i = PassInputs { locked_exercise_ids: BTreeSet::from(["ua1".to_string()]), ..beginner(0) };
    let r = eval(&snapshot(vec![("ua1", stalled_bouts(8))]), &i);
    assert_eq!(r.status, PassStatus::Hold);
}

#[test]
fn volume_up_when_muscle_progressing_fresh_and_adherent() {
    let s = Snapshot { sessions: sessions_meeting_this_weeks_target(), ..snapshot(vec![("ua1", progressing_bouts(8))]) };
    let r = eval(&s, &beginner(1));
    assert_eq!(r.status, PassStatus::Shadow);
    let d = single(&r);
    assert_eq!(d.kind, "volume_up");
    assert_eq!(d.payload.as_deref(), Some("4"));
    assert_eq!(d.target_key, "ua1");
}

#[test]
fn building_fatigue_holds_with_consolidation_guidance() {
    // Fatigue at 3/5 (sleep debt +2, sore cardio +1): below the deload line but climbing. Lifts are
    // progressing and target is 0 (no volume_up), so the pass is otherwise quiet: the smart call is
    // a consolidation week, not a generic "plan is working" hold.
    let mut s = snapshot(vec![("ua1", progressing_bouts(8))]);
    s.cardio = sore_cardio();
    s.health.sleep_nights = short_nights();
    let r = eval(&s, &beginner(0));
    assert_eq!(r.status, PassStatus::Hold);
    assert!(r.hold_reason.as_deref().unwrap().contains("consolidation"), "reason should propose a consolidation week: {:?}", r.hold_reason);
}

#[test]
fn volume_up_prioritises_the_lagging_muscle() {
    // Two qualifying muscles: CHEST climbing fast, BACK climbing slowly. The extra set goes to the
    // laggard (BACK), not the muscle already winning.
    let mut s = snapshot(vec![("ua1", progressing(5.0, 45.0, 8)), ("ub1", progressing(1.0, 45.0, 8))]);
    s.sessions = sessions_meeting_this_weeks_target();
    s.program[0].slots = vec![slot("ua1"), SlotSnap { muscle: MuscleGroup::Back, ..slot("ub1") }];
    let r = eval(&s, &beginner(1));
    assert_eq!(r.status, PassStatus::Shadow);
    let ups: Vec<_> = r.decisions.iter().filter(|d| d.kind == "volume_up").collect();
    assert_eq!(ups.len(), 1);
    assert_eq!(ups[0].target_key, "ub1");
}

#[test]
fn volume_up_blocked_by_drift_cap() {
    // Adherence deliberately SATISFIED, so the only thing left to block the extra set is the drift cap.
    let s = Snapshot { sessions: sessions_meeting_this_weeks_target(), ..snapshot(vec![("ua1", progressing_bouts(8))]) };
    let i = PassInputs { volume_net_by_muscle: BTreeMap::from([(MuscleGroup::Chest, 2)]), ..beginner(1) };
    assert_eq!(eval(&s, &i).status, PassStatus::Hold);
}

#[test]
fn volume_up_blocked_while_muscle_in_outcome_window() {
    // Adherence satisfied here too, so the muscle lock is the only thing under test.
    let s = Snapshot { sessions: sessions_meeting_this_weeks_target(), ..snapshot(vec![("ua1", progressing_bouts(8))]) };
    let i = PassInputs { volume_locked_muscles: BTreeSet::from([MuscleGroup::Chest]), ..beginner(1) };
    assert_eq!(eval(&s, &i).status, PassStatus::Hold);
}

/// 2 real bouts then 4 recent ones, 3 of them skipped: the slot is oversized.
fn chronically_skipped_history() -> Vec<Bout> {
    vec![bout(38, 45.0), bout(40, 45.0), skipped(48, 45.0), skipped(50, 45.0), bout(52, 45.0), skipped(54, 45.0)]
}

#[test]
fn volume_down_for_chronically_skipped_exercise() {
    let r = eval(&snapshot(vec![("ua1", chronically_skipped_history())]), &beginner(0));
    assert_eq!(r.status, PassStatus::Shadow);
    let d = single(&r);
    assert_eq!(d.kind, "volume_down");
    assert_eq!(d.payload.as_deref(), Some("2"));
}

#[test]
fn volume_up_never_targets_the_slot_the_skip_rule_is_trimming() {
    // The skipped slot is the muscle's unique smallest slot, so without the exclusion volume_up's
    // min-sets pick would land on it and ua2 would carry both a volume_down and a volume_up.
    let mut s = snapshot(vec![("ua1", progressing_bouts(8)), ("ua2", chronically_skipped_history())]);
    s.sessions = sessions_meeting_this_weeks_target();
    s.program[0].slots = vec![SlotSnap { target_sets: 4, ..slot("ua1") }, SlotSnap { target_sets: 3, ..slot("ua2") }];
    let r = eval(&s, &inputs("intermediate", 1));
    let ua2: Vec<_> = r.decisions.iter().filter(|d| d.target_key == "ua2").collect();
    assert_eq!(ua2.len(), 1);
    assert_eq!(ua2[0].kind, "volume_down");
    for d in r.decisions.iter().filter(|d| d.kind == "volume_up") { assert_eq!(d.target_key, "ua1"); }
}

#[test]
fn revert_proposals_take_priority_over_new_changes() {
    let revert = Decision { kind: "revert".into(), target_key: "ua2".into(), target_name: "Lift ua2".into(), summary: "Revert: swap".into(),
        reason: "didn't land".into(), day_key: "upper-a".into(), payload: Some("42".into()) };
    let i = PassInputs { revert_proposals: vec![revert], ..beginner(0) };
    let r = eval(&snapshot(vec![("ua1", stalled_bouts(8))]), &i);
    assert_eq!(r.status, PassStatus::Shadow);
    assert_eq!(kinds(&r), ["revert"]);
}

#[test]
fn declined_swap_is_not_re_proposed() {
    // The user skipped/reverted this exact rotation before: it must not reappear every week
    // (seam fix, finding 19). alt-1 is the only candidate, so declining it yields a hold.
    let i = PassInputs { declined_structural: BTreeSet::from(["swap:ua1:alt-1".to_string()]), ..beginner(0) };
    let r = eval(&snapshot(vec![("ua1", stalled_bouts(8))]), &i);
    assert_eq!(r.status, PassStatus::Hold);
}

#[test]
fn evaluate_is_deterministic() {
    let s = snapshot(vec![("ua1", stalled_bouts(8))]);
    assert_eq!(eval(&s, &beginner(0)), eval(&s, &beginner(0)));
}

// ── Block phases are policy, not copy ──

fn in_block(phase: BlockPhase, target: usize) -> PassInputs { PassInputs { block_phase: Some(phase), ..beginner(target) } }

/// Fresh, adherent, progressing: the exact state in which the reactive pass adds a set.
fn earning_more() -> Snapshot { Snapshot { sessions: sessions_meeting_this_weeks_target(), ..snapshot(vec![("ua1", progressing_bouts(8))]) } }

#[test]
fn accumulate_still_adds_a_set() {
    let r = eval(&earning_more(), &in_block(BlockPhase::Accumulate, 1));
    assert_eq!(single(&r).kind, "volume_up");
}

#[test]
fn intensify_holds_volume_however_fresh_the_athlete_reads() {
    let r = eval(&earning_more(), &in_block(BlockPhase::Intensify, 1));
    assert!(r.decisions.iter().all(|d| d.kind != "volume_up"), "Intensify never adds a set: {:?}", r.decisions);
}

#[test]
fn peak_trims_a_set_from_the_biggest_slot_and_adds_none() {
    let r = eval(&earning_more(), &in_block(BlockPhase::Peak, 1));
    assert!(r.decisions.iter().all(|d| d.kind != "volume_up"));
    let downs: Vec<_> = r.decisions.iter().filter(|d| d.kind == "volume_down").collect();
    assert_eq!(downs.len(), 1);
    let down = downs[0];
    assert_eq!(down.target_key, "ua1");
    assert_eq!(down.payload.as_deref(), Some("2"));
    assert!(down.reason.contains("Peak week"), "{}", down.reason);
}

/// New in Avex RS (not a Kotlin test): with no test week to arrive fresh for, Peak takes nothing.
#[test]
fn peak_takes_no_set_when_the_app_has_no_test_week() {
    let r = eval(&earning_more(), &PassInputs { peak_keeps_sets: true, ..in_block(BlockPhase::Peak, 1) });
    assert!(r.decisions.iter().all(|d| d.kind != "volume_down" && d.kind != "volume_up"), "{:?}", r.decisions);
}

#[test]
fn peak_keeps_the_structure_still_so_the_test_week_measures_what_was_built() {
    // The same stall that earns a swap in a reactive pass earns nothing structural in Peak: changing
    // the movement the week it is tested changes what the test measures.
    let stalled = snapshot(vec![("ua1", stalled_bouts(8))]);
    assert_eq!(single(&eval(&stalled, &beginner(0))).kind, "swap");
    let peak = eval(&stalled, &in_block(BlockPhase::Peak, 0));
    assert!(peak.decisions.iter().all(|d| d.kind != "swap" && d.kind != "rep_shift"), "{:?}", peak.decisions);
}

#[test]
fn rep_shift_lands_on_the_day_its_range_was_read_from() {
    // Audit 2026-09-26: Goblet Squat is lower-a 10-12 and lower-b 12-15. The shift was read off
    // lower-a ("from 10-12") but written to lower-b, so the heavy and light days swapped ranges.
    let heavy = SlotSnap { reps_text: "10-12".into(), swap_candidate_ids: vec![], ..slot("ua1") };
    let light = SlotSnap { reps_text: "12-15".into(), swap_candidate_ids: vec![], ..slot("ua1") };
    let mut s = Snapshot::new(NOW, TimeZone::UTC);
    s.program = vec![
        DaySnap { day_key: "lower-a".into(), name: "Lower A".into(), slots: vec![heavy] },
        DaySnap { day_key: "lower-b".into(), name: "Lower B".into(), slots: vec![light] },
    ];
    s.sessions = base_sessions();
    s.history.insert("ua1".into(), stalled_bouts(6));
    let r = eval(&s, &beginner(0));
    let shifts: Vec<_> = r.decisions.iter().filter(|d| d.kind == "rep_shift").collect();
    assert_eq!(shifts.len(), 1, "{:?}", r.decisions);
    assert_eq!(shifts[0].day_key, "lower-a");
    assert!(shifts[0].summary.contains("from 10-12"), "{}", shifts[0].summary);
}

#[test]
fn deload_week_with_no_deload_running_proposes_the_deload_itself() {
    // The block advanced into its deload week but nothing regenerated the program: the pass must
    // serve the week rather than propose more sets during it (the audit's repro).
    let r = eval(&earning_more(), &in_block(BlockPhase::Deload, 1));
    assert_eq!(r.status, PassStatus::Shadow);
    assert_eq!(kinds(&r), ["deload"]);
}

#[test]
fn deload_week_with_the_deload_already_running_holds_with_no_changes() {
    let s = Snapshot { last_deload_applied_ms: Some(NOW), ..earning_more() };
    let r = eval(&s, &in_block(BlockPhase::Deload, 1));
    assert_eq!(r.status, PassStatus::Hold);
    assert!(r.hold_reason.as_deref().unwrap().contains("Deload week"), "{:?}", r.hold_reason);
    assert!(r.decisions.is_empty());
}

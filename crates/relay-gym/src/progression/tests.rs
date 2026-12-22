// Ported from the Kotlin tests: domain/adapt/ProgressionAdvisorTest.kt, EffortModelTest.kt,
// RepRangeTest.kt, domain/coach/StaleLiftTest.kt and the layoff tests of LifeEventsTest.kt.
// Kotlin's names in snake case; where a test reads something not ported here (WeightPhase from
// weigh-ins), the reading is passed in and the comment says so.

use super::*;
use crate::library::ExerciseUnit::{Bodyweight, Dumbbell, Plates, Weight};
use EffortRating::{Brutal, Easy, Hard, JustRight};

fn close(a: f64, b: f64) { assert!((a - b).abs() < 1e-4, "{a} != {b}"); }

fn set(weight: Option<f64>, reps: i32) -> ProgSet { ProgSet::new(weight, reps) }
fn rpe(weight: f64, reps: i32, rpe: f64) -> ProgSet { ProgSet { rpe: Some(rpe), ..set(Some(weight), reps) } }
fn assisted(weight: Option<f64>, reps: i32) -> ProgSet { ProgSet { assisted: true, ..set(weight, reps) } }

#[derive(Clone)]
struct S {
    effort: Option<EffortRating>,
    reps: &'static str,
    unit: ExerciseUnit,
    intensity: IntensityIntent,
    readiness: Option<ReadinessScale>,
    db_max_lb: Option<f64>,
    fast_step: bool,
    consolidate: bool,
    phase: Option<BlockPhase>,
    weight_unit: WeightUnit,
    life_scale: f64,
    life_note: Option<String>,
}

fn s(effort: Option<EffortRating>) -> S {
    S { effort, reps: "8-10", unit: Dumbbell, intensity: IntensityIntent::Normal, readiness: None, db_max_lb: None, fast_step: false,
        consolidate: false, phase: None, weight_unit: WeightUnit::Lb, life_scale: 1.0, life_note: None }
}

impl S {
    fn run(&self, sets: &[ProgSet]) -> Option<WeightChange> {
        let mut a = SuggestArgs::new("ua1", "DB Bench Press", sets, self.effort, self.reps, self.unit, 15.0);
        a.intensity = self.intensity;
        a.readiness = self.readiness.clone();
        a.db_max_lb = self.db_max_lb;
        a.fast_step = self.fast_step;
        a.consolidate = self.consolidate;
        a.phase = self.phase;
        a.weight_unit = self.weight_unit;
        a.life_scale = self.life_scale;
        a.life_note = self.life_note.clone();
        suggest_next_load(&a, &AdaptThresholds::default())
    }
}

fn suggest(sets: &[ProgSet], effort: Option<EffortRating>) -> Option<WeightChange> { s(effort).run(sets) }

fn low(percent: i32) -> Option<ReadinessScale> { Some(ReadinessScale { percent, reason: "rough day".into(), confidence: Confidence::Medium }) }

// ── ProgressionAdvisorTest: cold start ──

#[test]
fn cold_start_no_previous_sets_stays_silent() { assert!(suggest(&[], Some(JustRight)).is_none()); }

#[test]
fn bodyweight_only_history_stays_silent() { assert!(suggest(&[set(None, 12)], Some(JustRight)).is_none()); }

#[test]
fn bodyweight_unit_never_suggests() {
    assert!(S { unit: Bodyweight, ..s(Some(Easy)) }.run(&[set(Some(45.0), 10)]).is_none());
}

// ── Bodyweight rep progression ──

fn suggest_reps(sets: &[ProgSet], effort: Option<EffortRating>) -> Option<RepProgression> {
    suggest_next_reps("pull1", "Pull-up", sets, effort, "8-12", &AdaptThresholds::default())
}

#[test]
fn bodyweight_reps_all_sets_at_range_top_ok_effort_suggests_one_more() {
    let r = suggest_reps(&[set(None, 12), set(None, 12)], Some(JustRight)).unwrap();
    assert_eq!((r.target_reps, r.from_reps.as_str()), (13, "8-12"));
}

#[test]
fn bodyweight_reps_mid_range_stays_silent() { assert!(suggest_reps(&[set(None, 9)], Some(JustRight)).is_none()); }

#[test]
fn bodyweight_reps_brutal_effort_stays_silent() { assert!(suggest_reps(&[set(None, 12)], Some(Brutal)).is_none()); }

#[test]
fn bodyweight_reps_no_history_stays_silent() { assert!(suggest_reps(&[], Some(JustRight)).is_none()); }

#[test]
fn bodyweight_reps_one_set_below_top_stays_silent() {
    assert!(suggest_reps(&[set(None, 12), set(None, 10)], Some(JustRight)).is_none());
}

#[test]
fn bodyweight_reps_all_assisted_stays_silent() {
    assert!(suggest_reps(&[assisted(None, 12), assisted(None, 12)], Some(JustRight)).is_none());
}

// ── Happy path ──

#[test]
fn all_top_sets_at_range_top_moderate_effort_suggests_one_step_up() {
    let r = suggest(&[set(Some(45.0), 10), set(Some(45.0), 10)], Some(JustRight)).unwrap();
    close(r.target_weight_lb, 47.5);
    close(r.delta_lb, 2.5);
    assert_eq!((r.input_text.as_str(), r.reason.as_str()), ("47.5", "hit top of range"));
}

#[test]
fn unrated_exercise_top_of_range_still_progresses() { assert!(suggest(&[set(Some(45.0), 10)], None).is_some()); }

#[test]
fn lighter_backoff_sets_do_not_block_progression() {
    close(suggest(&[set(Some(45.0), 10), set(Some(40.0), 6)], Some(JustRight)).unwrap().target_weight_lb, 47.5);
}

#[test]
fn one_top_set_short_of_range_top_shows_keep_going_cue_not_silence() {
    let r = suggest(&[set(Some(45.0), 10), set(Some(45.0), 8)], Some(JustRight)).unwrap();
    close(r.target_weight_lb, 45.0);
    close(r.delta_lb, 0.0);
    assert!(r.reason.contains("reach"), "{}", r.reason);
}

#[test]
fn below_range_top_single_set_shows_keep_going_cue() {
    let r = suggest(&[set(Some(45.0), 8)], Some(JustRight)).unwrap();
    close(r.target_weight_lb, 45.0);
    close(r.delta_lb, 0.0);
}

#[test]
fn below_range_top_amrap_has_no_top_stays_silent() {
    assert!(S { reps: "AMRAP", ..s(Some(JustRight)) }.run(&[set(Some(45.0), 8)]).is_none());
}

#[test]
fn brutal_rating_backs_off_one_step() {
    let r = suggest(&[set(Some(45.0), 8)], Some(Brutal)).unwrap();
    close(r.target_weight_lb, 42.5);
    assert_eq!(r.reason, "last rated brutal");
}

#[test]
fn hard_but_not_brutal_holds() { assert!(suggest(&[set(Some(45.0), 10)], Some(Hard)).is_none()); }

// ── Conflicting signals ──

#[test]
fn conflict_top_of_range_but_brutal_backs_off_instead_of_progressing() {
    assert!(suggest(&[set(Some(45.0), 10), set(Some(45.0), 10)], Some(Brutal)).unwrap().delta_lb < 0.0);
}

#[test]
fn conflict_high_rpe_outranks_easy_rating() {
    let r = suggest(&[rpe(45.0, 10, 9.5)], Some(Easy)).unwrap();
    assert!(r.delta_lb < 0.0 && r.reason.contains("RPE"));
}

#[test]
fn conflict_low_rpe_outranks_brutal_rating() { close(suggest(&[rpe(45.0, 10, 7.0)], Some(Brutal)).unwrap().delta_lb, 2.5); }

#[test]
fn mid_range_rpe_holds() { assert!(suggest(&[rpe(45.0, 10, 8.5)], Some(JustRight)).is_none()); }

#[test]
fn assisted_sets_are_excluded_from_the_baseline() {
    close(suggest(&[assisted(Some(50.0), 10), set(Some(45.0), 10)], Some(JustRight)).unwrap().target_weight_lb, 47.5);
}

// ── Unit awareness ──

#[test]
fn plates_top_of_range_adds_one_whole_plate_with_plate_count_text() {
    let r = S { reps: "10-12", unit: Plates, ..s(Some(JustRight)) }.run(&[set(Some(45.0), 12)]).unwrap();
    close(r.target_weight_lb, 60.0);
    close(r.delta_lb, 15.0);
    assert_eq!(r.input_text, "4 plates");
}

#[test]
fn plates_backoff_to_single_plate_says_one_plate() {
    assert_eq!(S { reps: "10-12", unit: Plates, ..s(Some(Brutal)) }.run(&[set(Some(30.0), 8)]).unwrap().input_text, "1 plate");
}

#[test]
fn plates_light_intensity_suppresses_the_increase() {
    assert!(S { reps: "10-12", unit: Plates, intensity: IntensityIntent::Light, ..s(Some(JustRight)) }.run(&[set(Some(45.0), 12)]).is_none());
}

#[test]
fn plates_brutal_at_one_plate_stays_silent_rather_than_suggest_zero() {
    assert!(S { unit: Plates, ..s(Some(Brutal)) }.run(&[set(Some(15.0), 10)]).is_none());
}

#[test]
fn plates_off_grid_weight_falls_back_to_explicit_lb_text() {
    let r = S { reps: "10-12", unit: Plates, ..s(Some(JustRight)) }.run(&[set(Some(50.0), 12)]).unwrap();
    close(r.target_weight_lb, 65.0);
    assert_eq!(r.input_text, "65 lb");
}

#[test]
fn dumbbell_light_intensity_scales_down_and_snaps_to_grid() {
    let r = S { intensity: IntensityIntent::Light, ..s(Some(JustRight)) }.run(&[set(Some(45.0), 10)]).unwrap();
    close(r.target_weight_lb, 42.5);
    assert!(r.reason.contains("intensity adjusted"));
}

// ── Readiness ──

#[test]
fn low_readiness_eases_the_suggestion_with_a_reason() {
    let r = S { readiness: low(-4), ..s(Some(JustRight)) }.run(&[set(Some(45.0), 10)]).unwrap();
    close(r.target_weight_lb, 45.0);
    assert!(r.reason.contains("eased 4%, readiness low"));
}

// ── The comeback ramp ──

#[test]
fn the_first_session_back_is_eased_and_says_why() {
    let r = S { reps: "8-12", unit: Weight, readiness: low(-3), life_scale: 0.9, life_note: Some("first session back after 3 weeks".into()), ..s(Some(JustRight)) }
        .run(&[set(Some(100.0), 8)]).unwrap();
    close(r.target_weight_lb, 85.0);
    assert!(r.reason.contains("eased 13%, first session back after 3 weeks"), "{}", r.reason);
    assert!(!r.reason.contains("readiness low"));
}

#[test]
fn no_ramp_leaves_the_suggestion_as_it_was() {
    let plain = S { readiness: low(-4), ..s(Some(JustRight)) }.run(&[set(Some(45.0), 10)]);
    let ramp1 = S { readiness: low(-4), life_scale: 1.0, ..s(Some(JustRight)) }.run(&[set(Some(45.0), 10)]);
    assert_eq!(plain, ramp1);
}

#[test]
fn explicit_intensity_pick_outranks_readiness() {
    let r = S { intensity: IntensityIntent::Hard, readiness: low(-5), ..s(Some(JustRight)) }.run(&[set(Some(45.0), 10)]).unwrap();
    close(r.target_weight_lb, 47.5);
    assert!(r.reason.contains("intensity adjusted") && !r.reason.contains("readiness"));
}

#[test]
fn low_readiness_suppresses_plate_increases() {
    assert!(S { reps: "10-12", unit: Plates, readiness: low(-3), ..s(Some(JustRight)) }.run(&[set(Some(45.0), 12)]).is_none());
}

#[test]
fn same_inputs_produce_the_same_suggestion() {
    let sets = [set(Some(45.0), 10), set(Some(45.0), 10)];
    assert_eq!(suggest(&sets, Some(JustRight)), suggest(&sets, Some(JustRight)));
}

// ── Plateau ladder ──

fn slot(unit: ExerciseUnit, reps: &str, swaps: &[&str]) -> SlotSnap {
    SlotSnap { exercise_id: "ua1".into(), name: "DB Bench Press".into(), unit, reps_text: reps.into(), swap_candidate_ids: swaps.iter().map(|s| s.to_string()).collect() }
}
fn dslot() -> SlotSnap { slot(Dumbbell, "8-10", &["alt-1", "alt-2", "alt-3", "alt-4"]) }

fn bout(weight: f64, reps: i32, effort: Option<EffortRating>, at: i64) -> Bout { Bout::new(at, effort, vec![set(Some(weight), reps)]) }

fn snapshot(bouts: Vec<Bout>, s: SlotSnap, unit: WeightUnit) -> Snapshot {
    Snapshot {
        program: vec![DaySnap { day_key: "upper-a".into(), slots: vec![s.clone()] }],
        history: HashMap::from([(s.exercise_id.clone(), bouts)]), plate_lb: 15.0, weight_unit: unit, ..Default::default()
    }
}
fn snap(bouts: Vec<Bout>) -> Snapshot { snapshot(bouts, dslot(), WeightUnit::Lb) }

fn eval(s: &Snapshot) -> Vec<Recommendation> { evaluate(s, &AdaptThresholds::default(), None) }

fn stalled(n: i64, effort: EffortRating) -> Vec<Bout> {
    std::iter::once(bout(45.0, 8, Some(JustRight), 0)).chain((1..=n).map(|i| bout(45.0, 8, Some(effort), i))).collect()
}

fn weight_change(r: &Recommendation) -> &WeightChange { match r { Recommendation::WeightChange(w) => w, o => panic!("{o:?}") } }
fn shift(r: &Recommendation) -> &RepRangeShift { match r { Recommendation::RepRangeShift(w) => w, o => panic!("{o:?}") } }

const DAY: i64 = DAY_MS;

fn comeback(post_gap: &[f64]) -> Snapshot {
    let pre: Vec<(f64, i64)> = [90.0, 92.5, 95.0, 97.5, 100.0, 100.0].iter().enumerate().map(|(i, w)| (*w, i as i64 * 3 * DAY)).collect();
    let return_at = pre.last().unwrap().1 + 42 * DAY;
    let post: Vec<(f64, i64)> = post_gap.iter().enumerate().map(|(i, w)| (*w, return_at + i as i64 * 3 * DAY)).collect();
    let all: Vec<(f64, i64)> = pre.into_iter().chain(post).collect();
    let mut s = snap(all.iter().map(|(w, at)| bout(*w, 8, Some(JustRight), *at)).collect());
    s.session_starts = all.iter().map(|(_, at)| *at).collect();
    s
}

#[test]
fn a_detraining_dip_after_a_layoff_is_not_a_plateau() {
    assert!(eval(&comeback(&[85.0, 87.5, 90.0, 92.5, 95.0, 95.0])).is_empty());
}

#[test]
fn a_real_stall_after_the_return_still_speaks() {
    assert_eq!(eval(&comeback(&[85.0; 7])).len(), 1);
}

#[test]
fn plateau_cold_start_four_bouts_is_not_enough() { assert!(eval(&snap(stalled(3, JustRight))).is_empty()); }

#[test]
fn plateau_four_stalled_at_low_effort_suggests_micro_load() {
    let recs = eval(&snap(stalled(4, JustRight)));
    let r = weight_change(&recs[0]);
    assert_eq!(recs.len(), 1);
    assert!(r.delta_lb > 0.0 && r.confidence == Confidence::Medium && r.reason.contains("4 sessions"));
}

#[test]
fn plateau_four_stalled_at_high_effort_suggests_reset_down() {
    let recs = eval(&snap(stalled(4, Brutal)));
    let r = weight_change(&recs[0]);
    assert!(r.delta_lb < 0.0);
    close(r.target_weight_lb, 40.0);
    assert!(r.reason.contains("build back up"));
}

#[test]
fn plateau_conflicting_signal_recent_improvement_resets_the_stall() {
    let mut b = stalled(5, JustRight);
    let n = b.len();
    b[n - 2] = bout(50.0, 8, Some(JustRight), 98);
    assert!(eval(&snap(b)).is_empty());
}

#[test]
fn plateau_six_stalled_escalates_to_rep_range_shift_high_confidence() {
    let recs = eval(&snap(stalled(6, JustRight)));
    let r = shift(&recs[0]);
    assert_eq!((r.from_reps.as_str(), r.to_reps.as_str(), r.confidence), ("8-10", "12-15", Confidence::High));
}

#[test]
fn plateau_high_rep_range_shifts_down_instead() {
    let recs = eval(&snapshot(stalled(6, JustRight), slot(Dumbbell, "12-15", &["alt-1"]), WeightUnit::Lb));
    assert_eq!(shift(&recs[0]).to_reps, "8-10");
}

#[test]
fn plateau_rep_shift_keeps_per_side_notation() {
    let high = eval(&snapshot(stalled(6, JustRight), slot(Dumbbell, "10-12/leg", &["a"]), WeightUnit::Lb));
    assert_eq!(shift(&high[0]).to_reps, "8-10/leg");
    let low = eval(&snapshot(stalled(6, JustRight), slot(Dumbbell, "8/arm", &["a"]), WeightUnit::Lb));
    assert_eq!(shift(&low[0]).to_reps, "12-15/arm");
}

#[test]
fn plateau_eight_stalled_escalates_to_variation_swap_capped_candidates() {
    let recs = eval(&snap(stalled(8, JustRight)));
    match &recs[0] {
        Recommendation::VariationSwap(v) => assert_eq!((v.candidate_ids.clone(), v.confidence), (vec!["alt-1".to_string(), "alt-2".into(), "alt-3".into()], Confidence::High)),
        o => panic!("{o:?}"),
    }
}

#[test]
fn plateau_eight_stalled_with_no_swap_candidates_falls_back_to_rep_shift() {
    let recs = eval(&snapshot(stalled(8, JustRight), slot(Dumbbell, "8-10", &[]), WeightUnit::Lb));
    assert!(matches!(recs[0], Recommendation::RepRangeShift(_)));
}

#[test]
fn plateau_skipped_bouts_do_not_count() {
    let b = stalled(4, JustRight).into_iter().map(|b| Bout { skipped: true, ..b }).collect();
    assert!(eval(&snap(b)).is_empty());
}

#[test]
fn plateau_bodyweight_slot_is_skipped() {
    assert!(eval(&snapshot(stalled(8, JustRight), slot(Bodyweight, "8-10", &["a"]), WeightUnit::Lb)).is_empty());
}

#[test]
fn plateau_evaluate_is_deterministic() {
    let s = snap(stalled(6, JustRight));
    assert_eq!(eval(&s), eval(&s));
}

// ── Dumbbell ceiling ──

#[test]
fn db_ceiling_at_heaviest_dumbbell_anchors_weight_and_suggests_reps() {
    let r = S { db_max_lb: Some(25.0), ..s(Some(JustRight)) }.run(&[set(Some(25.0), 10)]).unwrap();
    close(r.target_weight_lb, 25.0);
    close(r.delta_lb, 0.0);
    assert!(r.reason.contains("reps"));
}

#[test]
fn db_ceiling_below_ceiling_progresses_normally() {
    let r = S { db_max_lb: Some(25.0), ..s(Some(JustRight)) }.run(&[set(Some(20.0), 10)]).unwrap();
    close(r.target_weight_lb, 22.5);
    assert_eq!(r.reason, "hit top of range");
}

#[test]
fn db_ceiling_stale_setting_history_heavier_is_not_capped() {
    close(S { db_max_lb: Some(25.0), ..s(Some(JustRight)) }.run(&[set(Some(30.0), 10)]).unwrap().target_weight_lb, 32.5);
}

#[test]
fn db_ceiling_back_off_is_unaffected() {
    close(S { db_max_lb: Some(25.0), ..s(Some(Brutal)) }.run(&[set(Some(25.0), 10)]).unwrap().target_weight_lb, 22.5);
}

#[test]
fn db_ceiling_plates_are_unaffected() {
    close(S { unit: Plates, db_max_lb: Some(25.0), ..s(Some(JustRight)) }.run(&[set(Some(45.0), 10)]).unwrap().target_weight_lb, 60.0);
}

#[test]
fn barbell_weight_ignores_the_dumbbell_ceiling() {
    let r = S { unit: Weight, db_max_lb: Some(25.0), ..s(Some(JustRight)) }.run(&[set(Some(25.0), 10)]).unwrap();
    close(r.target_weight_lb, 27.5);
    assert_eq!(r.reason, "hit top of range");
}

// ── Step calibration ──

#[test]
fn fast_step_doubles_the_dumbbell_increment() {
    let r = S { fast_step: true, ..s(Some(JustRight)) }.run(&[set(Some(45.0), 10)]).unwrap();
    close(r.target_weight_lb, 50.0);
    assert!(r.reason.contains("calibrated"));
}

#[test]
fn consolidate_holds_the_weight_instead_of_progressing() {
    let r = S { consolidate: true, ..s(Some(JustRight)) }.run(&[set(Some(45.0), 10)]).unwrap();
    close(r.target_weight_lb, 45.0);
    close(r.delta_lb, 0.0);
    assert!(r.reason.contains("consolidate"));
}

#[test]
fn consolidate_does_not_affect_back_offs() {
    close(S { consolidate: true, ..s(Some(Brutal)) }.run(&[set(Some(45.0), 10)]).unwrap().target_weight_lb, 42.5);
}

#[test]
fn fast_step_still_respects_the_db_ceiling() {
    close(S { fast_step: true, db_max_lb: Some(47.5), ..s(Some(JustRight)) }.run(&[set(Some(45.0), 10)]).unwrap().target_weight_lb, 47.5);
}

// ── Session types ──

#[test]
fn technique_bouts_do_not_count_toward_a_stall() {
    let b = stalled(4, JustRight).into_iter().enumerate()
        .map(|(i, b)| if (2..=4).contains(&i) { Bout { session_type: "technique".into(), ..b } } else { b }).collect();
    assert!(eval(&snap(b)).is_empty());
}

#[test]
fn test_day_top_single_does_not_become_the_anchor_weight() {
    let mut b = stalled(4, JustRight);
    b.push(Bout { session_type: "test".into(), ..bout(95.0, 1, Some(Brutal), 99) });
    let recs = eval(&snap(b));
    assert_eq!(recs.len(), 1);
    close(weight_change(&recs[0]).previous_max_lb, 45.0);
}

#[test]
fn first_back_ramp_is_not_a_stall() {
    let b = stalled(4, JustRight).into_iter().map(|b| Bout { session_type: "first_back".into(), ..b }).collect();
    assert!(eval(&snap(b)).is_empty());
}

#[test]
fn deload_bouts_still_count_because_a_deload_is_planned_training() {
    let b = stalled(4, JustRight).into_iter().map(|b| Bout { session_type: "deload".into(), ..b }).collect();
    assert_eq!(eval(&snap(b)).len(), 1);
}

// ── Phase-aware stalls (A2). Kotlin reads the cut from weigh-ins (WeightPhase, not ported); the
// reading is passed in as `Snapshot::cutting`. ──

#[test]
fn flat_lift_while_cutting_is_not_escalated() {
    assert_eq!(eval(&snap(stalled(4, JustRight))).len(), 1, "control");
    assert!(eval(&Snapshot { cutting: true, ..snap(stalled(4, JustRight)) }).is_empty());
}

#[test]
fn declining_lift_while_cutting_still_speaks() {
    let b = std::iter::once(bout(50.0, 8, Some(JustRight), 0)).chain((1..=4).map(|i| bout(42.5, 8, Some(JustRight), i))).collect();
    assert_eq!(eval(&Snapshot { cutting: true, ..snap(b) }).len(), 1);
}

#[test]
fn flat_lift_while_bulking_is_still_a_plateau() { assert_eq!(eval(&snap(stalled(4, JustRight))).len(), 1); }

#[test]
fn sparse_weigh_ins_change_nothing() { assert_eq!(eval(&Snapshot { cutting: false, ..snap(stalled(4, JustRight)) }).len(), 1); }

#[test]
fn stall_with_sets_logged_to_failure_reads_as_high_effort_and_resets_down() {
    let fail = vec![ProgSet { to_failure: true, ..set(Some(45.0), 8) }];
    let b = std::iter::once(bout(45.0, 8, Some(JustRight), 0)).chain((1..=4).map(|i| Bout::new(i, None, fail.clone()))).collect();
    assert!(weight_change(&eval(&snap(b))[0]).delta_lb < 0.0);
}

// ── Unit grid ──

fn stored_kg(kg: f64) -> f64 { java_round(kg / 0.45359237 * 10.0) as f64 / 10.0 }
fn as_kg(lb: f64) -> f64 { lb * 0.45359237 }
fn closek(a: f64, b: f64) { assert!((a - b).abs() < 1e-3, "{a} != {b}"); }

#[test]
fn kg_user_top_of_range_progresses_by_a_whole_kg_step() {
    let r = S { weight_unit: WeightUnit::Kg, ..s(Some(JustRight)) }.run(&[set(Some(stored_kg(60.0)), 10)]).unwrap();
    closek(as_kg(r.target_weight_lb), 62.5);
    assert!(r.reason.starts_with("hit top of range"));
}

#[test]
fn kg_user_progression_is_loadable_across_the_range() {
    for kg in [20.0, 22.5, 40.0, 57.5, 100.0, 140.0] {
        let r = S { weight_unit: WeightUnit::Kg, ..s(Some(JustRight)) }.run(&[set(Some(stored_kg(kg)), 10)]).unwrap();
        closek(as_kg(r.target_weight_lb), kg + 2.5);
    }
}

#[test]
fn kg_user_back_off_drops_one_kg_step() {
    let r = S { weight_unit: WeightUnit::Kg, ..s(None) }.run(&[rpe(stored_kg(60.0), 10, 10.0)]).unwrap();
    closek(as_kg(r.target_weight_lb), 57.5);
}

#[test]
fn stones_user_progresses_by_half_a_stone() {
    closek(S { weight_unit: WeightUnit::St, ..s(Some(JustRight)) }.run(&[set(Some(140.0), 10)]).unwrap().target_weight_lb, 147.0);
}

#[test]
fn kg_user_plateau_micro_load_moves_on_the_kg_grid() {
    let lb = stored_kg(60.0);
    let b = (0..=4).map(|i| bout(lb, 8, Some(JustRight), i)).collect();
    closek(as_kg(weight_change(&eval(&snapshot(b, dslot(), WeightUnit::Kg))[0]).target_weight_lb), 62.5);
}

#[test]
fn kg_user_plateau_reset_moves_on_the_kg_grid() {
    let lb = stored_kg(60.0);
    let b = std::iter::once(bout(lb, 8, Some(JustRight), 0)).chain((1..=4).map(|i| bout(lb, 8, Some(Brutal), i))).collect();
    closek(as_kg(weight_change(&eval(&snapshot(b, dslot(), WeightUnit::Kg))[0]).target_weight_lb), 52.5);
}

// ── Same-weight cues are scaled ──

#[test]
fn keep_weight_low_readiness_eases_the_load_and_says_why() {
    let r = S { reps: "8-12", readiness: low(-5), ..s(Some(JustRight)) }.run(&[set(Some(100.0), 8)]).unwrap();
    close(r.target_weight_lb, 95.0);
    assert!(r.reason.contains("readiness low") && !r.reason.starts_with("keep this weight"));
}

#[test]
fn keep_weight_deload_week_drops_the_load() {
    let r = S { reps: "8-12", phase: Some(BlockPhase::Deload), ..s(Some(JustRight)) }.run(&[set(Some(100.0), 8)]).unwrap();
    close(r.target_weight_lb, 85.0);
    assert!(r.reason.contains("deload phase"));
}

#[test]
fn consolidate_deload_week_drops_the_load() {
    let r = S { consolidate: true, phase: Some(BlockPhase::Deload), ..s(Some(JustRight)) }.run(&[set(Some(100.0), 10)]).unwrap();
    close(r.target_weight_lb, 85.0);
    assert!(r.reason.contains("deload phase"));
}

#[test]
fn keep_weight_unscaled_day_keeps_the_exact_weight_lifted() {
    let lb = stored_kg(21.0);
    let r = S { weight_unit: WeightUnit::Kg, ..s(Some(JustRight)) }.run(&[set(Some(lb), 8)]).unwrap();
    close(r.target_weight_lb, lb);
    assert!(r.reason.starts_with("keep this weight"));
}

#[test]
fn keep_weight_hard_day_never_drops_below_the_weight_lifted() {
    let lb = stored_kg(21.0);
    close(S { intensity: IntensityIntent::Hard, weight_unit: WeightUnit::Kg, ..s(Some(JustRight)) }.run(&[set(Some(lb), 8)]).unwrap().target_weight_lb, lb);
}

#[test]
fn keep_weight_up_scaled_day_keeps_the_weight() {
    let r = S { reps: "8-12", intensity: IntensityIntent::Hard, ..s(Some(JustRight)) }.run(&[set(Some(100.0), 8)]).unwrap();
    close(r.target_weight_lb, 100.0);
    assert!(r.reason.starts_with("keep this weight"));
}

#[test]
fn keep_weight_small_ease_on_a_light_dumbbell_keeps_the_weight_and_eases_reps() {
    let r = S { reps: "8-12", readiness: low(-3), ..s(Some(JustRight)) }.run(&[set(Some(10.0), 8)]).unwrap();
    close(r.target_weight_lb, 10.0);
    assert!(r.reason.contains("ease the reps"));
}

#[test]
fn kg_user_at_heaviest_dumbbell_says_add_reps_not_capped() {
    let r = S { db_max_lb: Some(50.0), weight_unit: WeightUnit::Kg, ..s(Some(JustRight)) }.run(&[set(Some(stored_kg(22.5)), 10)]).unwrap();
    assert!(r.reason.starts_with("at your heaviest dumbbell"), "{}", r.reason);
}

#[test]
fn keep_weight_plates_low_readiness_stays_silent() {
    assert!(S { reps: "10-12", unit: Plates, readiness: low(-3), ..s(Some(JustRight)) }.run(&[set(Some(45.0), 8)]).is_none());
}

// ── Weighted timed history ──

fn timed(at: i64) -> Bout { Bout::new(at, Some(JustRight), vec![ProgSet { duration_seconds: Some(60), ..set(Some(45.0), 60) }]) }

#[test]
fn weighted_timed_only_history_does_not_crash_the_ladder() {
    let b: Vec<Bout> = (0..=6).map(timed).collect();
    assert!(eval(&snap(b.clone())).is_empty());
    assert!(cut_suppressed_stalls(&Snapshot { cutting: true, ..snap(b) }, &AdaptThresholds::default()).is_empty());
}

#[test]
fn timed_bouts_mixed_into_a_stall_are_ignored_not_fatal() {
    let mut b = stalled(4, JustRight);
    b.push(timed(99));
    assert_eq!(eval(&snap(b)).len(), 1);
}

#[test]
fn cut_suppressed_stalls_restarts_at_a_swap_like_evaluate() {
    let b: Vec<Bout> = (0..=4).map(|i| bout(45.0, 8, Some(JustRight), i))
        .chain((5..=6).map(|i| Bout { swapped_name: Some("Cable Fly".into()), ..bout(45.0, 8, Some(JustRight), i) })).collect();
    let s = Snapshot { cutting: true, ..snap(b) };
    assert!(eval(&s).is_empty());
    assert!(cut_suppressed_stalls(&s, &AdaptThresholds::default()).is_empty());
}

#[test]
fn rep_shift_carries_the_day_its_range_was_read_from() {
    let heavy = slot(Dumbbell, "10-12", &[]);
    let light = slot(Dumbbell, "12-15", &[]);
    let s = Snapshot {
        program: vec![DaySnap { day_key: "lower-a".into(), slots: vec![heavy] }, DaySnap { day_key: "lower-b".into(), slots: vec![light] }],
        history: HashMap::from([("ua1".to_string(), stalled(6, JustRight))]), plate_lb: 15.0, ..Default::default()
    };
    let recs = eval(&s);
    assert_eq!(recs.len(), 1);
    let r = shift(&recs[0]);
    assert_eq!((r.from_reps.as_str(), r.day_key.as_str()), ("10-12", "lower-a"));
}

// ── EffortModelTest ──

fn es(rpe: Option<f64>, to_failure: bool, set_type: Option<&str>, tag: Option<&str>) -> ProgSet {
    ProgSet { rpe, to_failure, set_type: set_type.map(Into::into), difficulty_tag: tag.map(Into::into), ..set(Some(100.0), 8) }
}
fn read(sets: &[ProgSet], prev: Option<EffortRating>) -> EffortReading { read_effort(sets, prev, &AdaptThresholds::default()) }

#[test]
fn no_signals_allows_progress_matching_v2() {
    let r = read(&[es(None, false, None, None)], None);
    assert!(r.room_to_progress && !r.back_off && !r.high_effort);
}

#[test]
fn rpe_only_behaves_like_v2() {
    assert!(read(&[es(Some(7.0), false, None, None)], None).room_to_progress);
    assert!(!read(&[es(Some(8.5), false, None, None)], None).room_to_progress);
    assert!(read(&[es(Some(9.5), false, None, None)], None).back_off);
    assert!(read(&[es(Some(9.0), false, None, None)], None).high_effort);
}

#[test]
fn exercise_rating_only_behaves_like_v2() {
    let p = [es(None, false, None, None)];
    assert!(read(&p, Some(JustRight)).room_to_progress);
    assert!(!read(&p, Some(Hard)).room_to_progress);
    assert!(read(&p, Some(Brutal)).back_off);
    assert!(read(&p, Some(Hard)).high_effort);
}

#[test]
fn set_taken_to_failure_blocks_progress_and_backs_off_without_any_rpe() {
    let r = read(&[es(None, false, None, None), es(None, true, None, None)], None);
    assert!(!r.room_to_progress && r.back_off && r.high_effort);
    assert_eq!(r.back_off_reason, "last set taken to failure");
}

#[test]
fn past_failure_techniques_read_as_failure() {
    for ty in ["drop", "myo", "rest_pause", "negative"] {
        let r = read(&[es(None, false, Some(ty), None)], None);
        assert!(!r.room_to_progress && r.back_off, "{ty}");
    }
}

#[test]
fn ordinary_set_types_are_not_failure_signals() {
    for ty in ["paused", "partial", "isometric", "cluster", "emom"] {
        let r = read(&[es(None, false, Some(ty), None)], None);
        assert!(r.room_to_progress && !r.back_off, "{ty}");
    }
}

#[test]
fn difficulty_tag_speaks_only_when_no_rpe() {
    assert!(!read(&[es(None, false, None, Some("hard"))], None).room_to_progress);
    assert!(read(&[es(None, false, None, Some("hard"))], None).high_effort);
    assert!(read(&[es(None, false, None, Some("easy"))], Some(Hard)).room_to_progress);
    assert!(read(&[es(Some(7.0), false, None, Some("hard"))], None).room_to_progress);
}

#[test]
fn mixed_tags_do_not_read_as_easy_throughout() {
    assert!(!read(&[es(None, false, None, Some("easy")), es(None, false, None, None)], Some(Hard)).room_to_progress);
}

#[test]
fn warmup_sets_never_speak_for_effort() {
    let sets = [es(Some(5.0), false, Some(SET_TYPE_WARMUP), None), es(Some(9.5), false, None, None)];
    assert!(read(&sets, None).back_off);
    assert_eq!(effort_working_sets(&sets).len(), 1);
}

#[test]
fn warmup_tagged_to_failure_is_ignored() {
    assert!(read(&[es(None, true, Some(SET_TYPE_WARMUP), None), es(Some(7.0), false, None, None)], None).room_to_progress);
}

#[test]
fn rpe_outranks_failure_flag_for_the_back_off_sentence() {
    let r = read(&[es(Some(9.5), true, None, None)], None);
    assert!(r.back_off);
    assert_eq!(r.back_off_reason, "last RPE hit 9.5");
}

#[test]
fn failure_at_low_rpe_still_blocks_progress() {
    let r = read(&[es(Some(8.0), true, None, None)], None);
    assert!(!r.room_to_progress && !r.back_off);
}

#[test]
fn effort_is_deterministic() {
    let sets = [es(Some(9.0), false, None, None), es(None, true, None, Some("hard"))];
    assert_eq!(read(&sets, Some(Hard)), read(&sets, Some(Hard)));
}

// ── RepRangeTest ──

fn rr(min: i32, max: i32) -> Option<RepRange> { Some(RepRange { min, max }) }

#[test]
fn a_plain_count_is_a_range_of_one() { assert_eq!(RepRange::parse("15"), rr(15, 15)); }

#[test]
fn a_hyphenated_range_parses_both_ends() {
    assert_eq!(RepRange::parse("8-12"), rr(8, 12));
    assert_eq!(RepRange::parse("10-15"), rr(10, 15));
}

#[test]
fn the_per_side_forms_the_library_actually_uses_still_parse() {
    assert_eq!(RepRange::parse("10/leg"), rr(10, 10));
    assert_eq!(RepRange::parse("12-15/leg"), rr(12, 15));
    assert_eq!(RepRange::parse("8-10/leg"), rr(8, 10));
}

#[test]
fn a_hold_time_is_not_a_rep_range() {
    for t in ["30-60s", "20-40s", "20-45s"] { assert_eq!(RepRange::parse(t), None); }
}

#[test]
fn text_that_is_not_a_rep_count_at_all_yields_nothing() {
    for t in ["AMRAP", "", "as many as you can"] { assert_eq!(RepRange::parse(t), None); }
}

#[test]
fn a_set_times_reps_prescription_is_not_a_range_either() { assert_eq!(RepRange::parse("3 x 10"), None); }

#[test]
fn surrounding_whitespace_is_tolerated() {
    assert_eq!(RepRange::parse("  8-12 "), rr(8, 12));
    assert_eq!(RepRange::parse("8 - 12"), rr(8, 12));
}

// ── StaleLiftTest ──

const NOW: i64 = 1_000 * DAY;

#[test]
fn a_lift_trained_last_week_is_not_eased() {
    assert_eq!(stale_lift_scale(Some(NOW - 7 * DAY), NOW), 1.0);
    assert_eq!(stale_lift_note(Some(NOW - 7 * DAY), NOW), None);
}

#[test]
fn a_lift_left_for_three_weeks_takes_the_ramp_and_says_why() {
    assert_eq!(stale_lift_scale(Some(NOW - 21 * DAY), NOW), RAMP_SCALE);
    assert_eq!(stale_lift_note(Some(NOW - 21 * DAY), NOW).as_deref(), Some("first time on this lift in 3 weeks"));
    assert_eq!(stale_lift_note(Some(NOW - 45 * DAY), NOW).as_deref(), Some("first time on this lift in 6 weeks"));
}

#[test]
fn a_lift_with_no_earlier_bout_has_nothing_to_ease_from() {
    assert_eq!(stale_lift_scale(None, NOW), 1.0);
    assert_eq!(stale_lift_note(None, NOW), None);
}

// ── LifeEventsTest: the layoff tests (sick, soreness, injury and verdicts are the weekly pass's) ──

const LNOW: i64 = 200 * DAY;
fn ago(days: &[i64]) -> Vec<i64> { days.iter().map(|d| LNOW - d * DAY).collect() }

#[test]
fn ordinary_training_week_has_no_layoff() { assert_eq!(layoff(&ago(&[1, 3, 5]), LNOW, 0), None); }

#[test]
fn no_sessions_at_all_is_not_a_layoff() { assert_eq!(layoff(&[], LNOW, 0), None); }

#[test]
fn three_weeks_away_reads_as_an_ongoing_layoff() {
    let l = layoff(&ago(&[21, 24]), LNOW, 0).unwrap();
    assert!(l.away && !l.returning);
    assert_eq!(l.days, 21);
    assert_eq!(l.load_scale(), RAMP_SCALE);
    assert_eq!(l.ramp_note().as_deref(), Some("first session back after 3 weeks"));
}

#[test]
fn gaps_under_three_weeks_read_in_days_and_longer_ones_in_weeks() {
    assert_eq!(gap_phrase(16), "16 days");
    assert_eq!(gap_phrase(21), "3 weeks");
    assert_eq!(gap_phrase(94), "13 weeks");
}

#[test]
fn a_short_break_is_not_a_layoff() { assert_eq!(layoff(&ago(&[6, 9]), LNOW, 0), None); }

#[test]
fn first_week_back_ramps() {
    let l = layoff(&ago(&[30, 28, 2]), LNOW, 0).unwrap();
    assert!(!l.away && l.returning);
    assert_eq!(l.days, 26);
    assert_eq!(l.load_scale(), RAMP_SCALE);
}

#[test]
fn the_ramp_eases_a_lift_once_not_every_session_of_the_week() {
    let l = layoff(&ago(&[30, 4, 2]), LNOW, 0).unwrap();
    assert_eq!(l.load_scale_from(Some(LNOW - 30 * DAY)), RAMP_SCALE);
    assert_eq!(l.load_scale_from(Some(LNOW - 4 * DAY)), 1.0);
    assert_eq!(l.load_scale_from(Some(LNOW - 2 * DAY)), 1.0);
    assert_eq!(l.load_scale_from(None), RAMP_SCALE);
    let away = layoff(&ago(&[30, 28]), LNOW, 0).unwrap();
    assert_eq!(away.load_scale_from(Some(LNOW - 28 * DAY)), RAMP_SCALE);
}

#[test]
fn ramp_expires_after_a_week_of_training() {
    let l = layoff(&ago(&[40, 38, 10, 2]), LNOW, 0);
    assert!(l.as_ref().is_none_or(|l| !l.returning));
    assert_eq!(l.map_or(1.0, |l| l.load_scale()), 1.0);
}

#[test]
fn layoff_is_deterministic() {
    assert_eq!(layoff(&ago(&[30, 28, 2]), LNOW, 0), layoff(&ago(&[2, 30, 28]), LNOW, 0));
}

// ── The helpers Kotlin formats with ──

#[test]
fn trim_rounds_half_up_like_javas_formatter() {
    assert_eq!(trim(47.5), "47.5");
    assert_eq!(trim(45.0), "45");
    assert_eq!(trim(42.75), "42.8");
    assert_eq!(trim(0.25), "0.3");
    assert_eq!(trim(9.96), "10.0");
    assert_eq!(trim(137.79), "137.8");
}

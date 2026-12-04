// Ported from the Kotlin test domain/adapt/DeloadAdvisorTest.kt: 25 of 25 ported.
// Fixtures pin "now" to day 60 and build the fatigue window (days 46-60) and the prior window
// (days 32-46) explicitly, as the Kotlin ones do.

use super::super::fatigue::{self, FatigueAssessment};
use super::super::*;
use crate::progression::{AdaptThresholds, Bout, Confidence, EffortRating, ProgSet, SET_TYPE_WARMUP};
use jiff::tz::TimeZone;

const DAY: i64 = DAY_MS;
const NOW: i64 = 60 * DAY;

fn session(start_day: i64, volume: f64, session_type: &str) -> SessionSnap {
    SessionSnap { started_at: start_day * DAY, finished_at: Some(start_day * DAY + 3_600_000), total_volume_lb: Some(volume),
        session_type: session_type.into(), ..Default::default() }
}

/// 4 sessions in the fatigue window at flat volume + 4 in the prior window: 8 total.
fn base_sessions() -> Vec<SessionSnap> {
    (0..4).map(|i| session(34 + i * 3, 1100.0, "normal")).chain((0..4).map(|i| session(48 + i * 3, 1000.0, "normal"))).collect()
}

fn set(weight: f64, reps: i32) -> ProgSet { ProgSet::new(Some(weight), reps) }

fn bout(start_day: i64, effort: Option<EffortRating>, sets: Vec<ProgSet>) -> Bout { Bout::new(start_day * DAY, effort, sets) }
fn plain_bout(start_day: i64, effort: Option<EffortRating>) -> Bout { bout(start_day, effort, vec![set(45.0, 8)]) }

/// 6 brutal-rated bouts inside the window: the effort-inflation driver's fuel (+2).
fn brutal_window_bouts() -> Vec<Bout> { (0..6).map(|i| plain_bout(48 + i * 2, Some(EffortRating::Brutal))).collect() }

fn sore_cardio() -> Vec<CardioSnap> {
    vec![CardioSnap { date: NOW - 2 * DAY, kind: "rest".into(), duration_min: 0, rest_reason: Some("sore".into()), ..Default::default() }]
}

/// Default sessions and brutal bouts under "ua1", no cardio, no health; the caller sets what it needs.
fn snapshot() -> Snapshot { snapshot_of(vec![("ua1", brutal_window_bouts())]) }

fn snapshot_of(history: Vec<(&str, Vec<Bout>)>) -> Snapshot {
    let mut s = Snapshot::new(NOW, TimeZone::UTC);
    s.sessions = base_sessions();
    s.history = history.into_iter().map(|(k, v)| (k.to_string(), v)).collect();
    s
}

/// Calm, single-set bouts that fire NO driver on their own: a clean stage for one recovery signal.
fn calm_bouts() -> Vec<Bout> { (0..6).map(|i| plain_bout(48 + i * 2, Some(EffortRating::JustRight))).collect() }

fn calm() -> Snapshot { snapshot_of(vec![("ua1", calm_bouts())]) }

fn nights(count: i64, duration_min: i32) -> Vec<(i64, i32)> { (0..count).map(|i| (NOW - (1 + i) * DAY, duration_min)).collect() }

/// `count` readings inside the fatigue window, as many in the prior month.
fn hr(window_bpm: i32, prior_bpm: i32, count: i64) -> Vec<(i64, i32)> {
    (0..count).map(|i| (NOW - (1 + i) * DAY, window_bpm)).chain((0..count).map(|i| ((20 + i) * DAY, prior_bpm))).collect()
}

fn evaluate(s: &Snapshot) -> Option<fatigue::DeloadSuggestion> { fatigue::evaluate(s, &AdaptThresholds::default()) }
fn fatigue_of(s: &Snapshot) -> Option<FatigueAssessment> { fatigue::fatigue(s, &AdaptThresholds::default()) }

fn has_driver(f: &FatigueAssessment, needle: &str) -> bool { f.drivers.iter().any(|d| d.contains(needle)) }

// ── Cold start ──

#[test]
fn cold_start_too_few_sessions_stays_silent() {
    let s = Snapshot { sessions: base_sessions()[..7].to_vec(), cardio: sore_cardio(), ..snapshot() };
    assert!(evaluate(&s).is_none());
}

#[test]
fn cold_start_history_shorter_than_one_window_stays_silent() {
    // 8 sessions but all inside the last 14 days: no prior window to trend against.
    let recent_only = (0..8).map(|i| session(47 + i, 1000.0, "normal")).collect();
    let s = Snapshot { sessions: recent_only, cardio: sore_cardio(), ..snapshot() };
    assert!(evaluate(&s).is_none());
}

// ── Happy path ──

#[test]
fn effort_inflation_plus_sleep_debt_plus_soreness_fires_at_medium_with_named_drivers() {
    // +2 effort inflation, +2 sleep debt (HC), +1 sore = 5: exactly the threshold.
    let mut s = snapshot();
    s.cardio = sore_cardio();
    s.health.sleep_nights = nights(6, 360);
    let rec = evaluate(&s).unwrap();
    assert_eq!(rec.score, 5);
    assert_eq!(rec.confidence, Confidence::Medium);
    assert_eq!(rec.drivers.len(), 3);
    assert!(rec.reason.contains("hard/brutal at flat volume"));
    assert!(rec.reason.contains("sleep"));
    assert!(rec.reason.contains("soreness"));
}

#[test]
fn adding_e1rm_regression_raises_to_high_confidence() {
    // Two lifts whose window-best e1RM sits below 95% of the prior month's best: +2 -> 7.
    let regressing = || vec![
        bout(36, None, vec![set(50.0, 8)]), // prior window best
        bout(50, None, vec![set(42.5, 8)]), // window best: regressed
    ];
    let mut s = snapshot_of(vec![("ua1", brutal_window_bouts()), ("ua2", regressing()), ("ua3", regressing())]);
    s.cardio = sore_cardio();
    s.health.sleep_nights = nights(6, 360);
    let rec = evaluate(&s).unwrap();
    assert_eq!(rec.score, 7);
    assert_eq!(rec.confidence, Confidence::High);
    assert!(rec.reason.contains("2 lifts below last month's strength"));
}

// ── Conflicting / suppressing signals ──

#[test]
fn recent_deload_mutes_the_advisor_even_with_fatigue_signals() {
    let mut with_deload = base_sessions();
    with_deload.push(session(56, 1000.0, "deload"));
    let s = Snapshot { sessions: with_deload, cardio: sore_cardio(), ..snapshot() };
    assert!(evaluate(&s).is_none());
}

#[test]
fn persisted_deload_marker_mutes_the_advisor_before_any_deload_session_exists() {
    // A deload was just applied (the pref marker is set) but no deload-tagged session has been
    // logged yet. The marker alone must suppress, or the very next pass re-proposes the deload it
    // just ran: the recurring-deload churn (seam fix #18).
    let s = Snapshot { cardio: sore_cardio(), last_deload_applied_ms: Some(NOW - 2 * DAY), ..snapshot() };
    assert!(evaluate(&s).is_none());
}

#[test]
fn conflicting_signals_training_going_well_calendar_alone_never_fires() {
    // Effort fine, no soreness: only time has passed. Score stays below threshold: a date is not fatigue.
    let happy_bouts = (0..6).map(|i| plain_bout(48 + i * 2, Some(EffortRating::JustRight))).collect();
    // Spread history beyond 8 weeks so the "overdue" driver alone is in play.
    let long_history = (0..8).map(|i| session(1 + i * 7, 1000.0, "normal")).collect();
    let s = Snapshot { sessions: long_history, ..snapshot_of(vec![("ua1", happy_bouts)]) };
    assert!(evaluate(&s).is_none());
}

#[test]
fn sick_outweighs_sore() {
    let sick_cardio = vec![
        CardioSnap { date: NOW - 2 * DAY, kind: "rest".into(), duration_min: 0, rest_reason: Some("sore".into()), ..Default::default() },
        CardioSnap { date: NOW - 3 * DAY, kind: "rest".into(), duration_min: 0, rest_reason: Some("sick".into()), ..Default::default() },
    ];
    let mut s = snapshot();
    s.cardio = sick_cardio;
    s.health.sleep_nights = nights(6, 360);
    let rec = evaluate(&s).unwrap();
    assert_eq!(rec.score, 6); // 2 effort + 2 sleep + 2 sick, the sore +1 must not stack
    assert!(rec.reason.contains("sick"));
}

// ── Health Connect recovery drivers (additive, gated) ──

#[test]
fn no_health_data_adds_no_recovery_drivers() {
    // The clean stage with empty HealthSnap must score 0: HC is purely additive.
    let f = fatigue_of(&calm()).unwrap();
    assert_eq!(f.score, 0);
    assert!(f.drivers.is_empty());
}

#[test]
fn sleep_debt_fires_when_averaging_below_target() {
    // 6 nights at 6h (360 min, under the 390 ceiling) -> +2, on an otherwise-silent snapshot.
    let mut s = calm();
    s.health.sleep_nights = nights(6, 360);
    let f = fatigue_of(&s).unwrap();
    assert_eq!(f.score, 2);
    assert!(has_driver(&f, "6.0h sleep over 6 nights"));
}

#[test]
fn sleep_debt_silent_when_well_rested_or_too_few_nights() {
    // Enough nights but a healthy average: no driver.
    let mut rested = calm();
    rested.health.sleep_nights = nights(6, 450);
    assert_eq!(fatigue_of(&rested).unwrap().score, 0);
    // Short nights but below the count gate (4 < 5): too sparse to judge, stays silent.
    let mut sparse = calm();
    sparse.health.sleep_nights = nights(4, 330);
    assert_eq!(fatigue_of(&sparse).unwrap().score, 0);
}

#[test]
fn resting_hr_fires_when_elevated_above_own_baseline() {
    // Window 62 bpm vs prior 55 bpm = +7 >= 5 threshold -> +2.
    let mut s = calm();
    s.health.resting_hr = hr(62, 55, 5);
    let f = fatigue_of(&s).unwrap();
    assert_eq!(f.score, 2);
    assert!(has_driver(&f, "resting HR up 7 bpm vs your baseline"));
}

#[test]
fn resting_hr_silent_when_within_normal_drift() {
    // Only +3 bpm over baseline: under the 5 bpm threshold, no driver.
    let mut s = calm();
    s.health.resting_hr = hr(58, 55, 5);
    assert_eq!(fatigue_of(&s).unwrap().score, 0);
}

#[test]
fn recovery_drivers_stack_with_training_signals_to_cross_threshold() {
    // sleep debt (+2) + elevated resting HR (+2) + soreness (+1) = 5 -> fires at MEDIUM.
    let mut s = calm();
    s.cardio = sore_cardio();
    s.health.sleep_nights = nights(6, 360);
    s.health.resting_hr = hr(62, 55, 5);
    let rec = evaluate(&s).unwrap();
    assert_eq!(rec.score, 5);
    assert_eq!(rec.confidence, Confidence::Medium);
    assert!(rec.reason.contains("sleep"));
    assert!(rec.reason.contains("resting HR"));
}

// ── A1 drivers: mood, HRV, daily steps (additive, gated) ──

fn moods(low: i64, good: i64) -> Vec<MoodSnap> {
    (0..low).map(|i| MoodSnap { recorded_at: NOW - (1 + i) * DAY, mood: "drained".into() })
        .chain((0..good).map(|i| MoodSnap { recorded_at: NOW - (8 + i) * DAY, mood: "good".into() })).collect()
}

fn hrv(window_ms: f64, prior_ms: f64, count: i64) -> Vec<(i64, f64)> {
    (0..count).map(|i| (NOW - (1 + i) * DAY, window_ms)).chain((0..count).map(|i| ((20 + i) * DAY, prior_ms))).collect()
}

fn steps(per_day: i32, days: i64) -> Vec<(i64, i32)> { (0..days).map(|i| (NOW - (1 + i) * DAY, per_day)).collect() }

fn mood_snapshot(moods: Vec<MoodSnap>) -> Snapshot { Snapshot { moods, ..calm() } }

#[test]
fn mood_fires_when_most_recent_sessions_felt_rough() {
    // 4 of 6 window ratings drained (67% >= 50%) -> +1 on an otherwise-silent snapshot.
    let f = fatigue_of(&mood_snapshot(moods(4, 2))).unwrap();
    assert_eq!(f.score, 1);
    assert!(has_driver(&f, "felt drained or off"));
}

#[test]
fn mood_silent_when_sessions_feel_fine_or_too_few_ratings() {
    assert_eq!(fatigue_of(&mood_snapshot(moods(1, 5))).unwrap().score, 0);
    // Below the 4-rating gate: sparse data must not speak.
    assert_eq!(fatigue_of(&mood_snapshot(moods(3, 0))).unwrap().score, 0);
}

#[test]
fn hrv_fires_when_suppressed_below_own_baseline() {
    // Window 44 ms vs prior 55 ms = -20% >= 12% threshold -> +2.
    let mut s = calm();
    s.health.hrv = hrv(44.0, 55.0, 6);
    let f = fatigue_of(&s).unwrap();
    assert_eq!(f.score, 2);
    assert!(has_driver(&f, "HRV down 20%"));
}

#[test]
fn hrv_silent_within_normal_noise_or_too_few_readings() {
    // -5% is night-to-night noise, not fatigue.
    let mut noise = calm();
    noise.health.hrv = hrv(52.0, 55.0, 6);
    assert_eq!(fatigue_of(&noise).unwrap().score, 0);
    // Below the 5-sample gate on each side.
    let mut sparse = calm();
    sparse.health.hrv = hrv(40.0, 55.0, 3);
    assert_eq!(fatigue_of(&sparse).unwrap().score, 0);
}

#[test]
fn daily_steps_fire_only_on_sustained_high_movement() {
    let mut busy = calm();
    busy.health.daily_steps = steps(16_000, 8);
    let busy = fatigue_of(&busy).unwrap();
    assert_eq!(busy.score, 1);
    assert!(has_driver(&busy, "steps a day"));
    // An ordinary week of walking is not fatigue.
    let mut walking = calm();
    walking.health.daily_steps = steps(7_000, 8);
    assert_eq!(fatigue_of(&walking).unwrap().score, 0);
    // Too few days to judge.
    let mut few = calm();
    few.health.daily_steps = steps(16_000, 4);
    assert_eq!(fatigue_of(&few).unwrap().score, 0);
}

#[test]
fn a1_drivers_are_absent_without_their_data() {
    // The pre-A1 clean stage must still score 0: every new driver is additive.
    let f = fatigue_of(&calm()).unwrap();
    assert_eq!(f.score, 0);
    for name in ["Session mood", "Heart-rate variability", "Daily movement"] {
        assert!(f.checks.iter().any(|c| c.name == name && c.reading == "no data"), "{name}: {:?}", f.checks);
    }
}

// ── Session types that aren't ordinary training (A1) ──

#[test]
fn technique_and_test_bouts_do_not_feed_fatigue_drivers() {
    // Same brutal bouts that normally fire effort inflation (+2), but logged on technique days.
    let technique_bouts = brutal_window_bouts().into_iter().map(|b| Bout { session_type: "technique".into(), ..b }).collect();
    let f = fatigue_of(&snapshot_of(vec![("ua1", technique_bouts)])).unwrap();
    assert_eq!(f.score, 0);
}

#[test]
fn test_day_pr_does_not_mask_a_real_regression() {
    // Prior month best 50 lb; the window's only *training* bout regressed to 42.5, but a test day
    // hit 55. Counting the test day would hide the regression on both lifts.
    let lift = || vec![
        bout(36, None, vec![set(50.0, 8)]),
        bout(50, None, vec![set(42.5, 8)]),
        Bout { session_type: "test".into(), ..bout(52, None, vec![set(55.0, 1)]) },
    ];
    let f = fatigue_of(&snapshot_of(vec![("ua1", calm_bouts()), ("ua2", lift()), ("ua3", lift())])).unwrap();
    assert_eq!(f.score, 2);
    assert!(has_driver(&f, "2 lifts below last month's strength"));
}

#[test]
fn a_swap_inside_the_slot_is_not_a_regression() {
    // Barbell row in the prior month (e1RM ~213), then a dumbbell row swapped into the same slot
    // (~83). Two different lifts under one key: neither one lost strength (H-06).
    let swapped = || vec![
        Bout { performed_exercise_id: Some("bb-row".into()), ..bout(36, None, vec![set(160.0, 8)]) },
        Bout { performed_exercise_id: Some("db-row".into()), ..bout(50, None, vec![set(62.5, 8)]) },
    ];
    let f = fatigue_of(&snapshot_of(vec![("ua1", calm_bouts()), ("ua2", swapped()), ("ua3", swapped())])).unwrap();
    assert_eq!(f.score, 0);
}

#[test]
fn a_warm_up_is_not_the_first_set_of_a_rep_drop_off() {
    // 12-rep warm-up, then 5, 5, 5 working: no fade at all, but read from the warm-up it is 58%.
    let warmup = ProgSet { set_type: Some(SET_TYPE_WARMUP.into()), ..set(95.0, 12) };
    let bouts = (0..6).map(|i| {
        let mut sets = vec![warmup.clone()];
        sets.extend((0..3).map(|_| set(185.0, 5)));
        bout(48 + i * 2, Some(EffortRating::JustRight), sets)
    }).collect();
    let f = fatigue_of(&snapshot_of(vec![("ua1", bouts)])).unwrap();
    assert!(f.drivers.iter().all(|d| !d.contains("reps dropping")), "{:?}", f.drivers);
}

// ── Determinism ──

#[test]
fn same_snapshot_produces_the_same_suggestion() {
    let mut s = snapshot();
    s.cardio = sore_cardio();
    s.health.sleep_nights = nights(6, 360);
    assert_eq!(evaluate(&s), evaluate(&s));
}

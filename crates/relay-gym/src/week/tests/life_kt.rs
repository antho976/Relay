// Ported from the Kotlin tests domain/coach/LifeEventsTest.kt (18 of 18 ported) and
// domain/coach/WeightPhaseTest.kt (12 of 12 ported). Kotlin's names in snake case.
//
// Nine of LifeEventsTest's tests read the layoff alone, and `progression/tests.rs` ported those to
// `progression::layoff` already (ordinary_training_week_has_no_layoff, no_sessions_at_all_is_not_a_layoff,
// three_weeks_away_reads_as_an_ongoing_layoff, gaps_under_three_weeks_read_in_days_and_longer_ones_in_weeks,
// a_short_break_is_not_a_layoff, first_week_back_ramps, the_ramp_eases_a_lift_once_not_every_session_of_the_week,
// ramp_expires_after_a_week_of_training, layoff_is_deterministic). They are here too, against `life::assess`
// and `life::layoff` (the same read on the zone's calendar, which is the one the weekly pass calls), with the
// parts that need `assess` (ease-off, the explain line, the sick flag).
//
// Ported with a difference (1): noEntries_isUnknown also asserts `WeightPhase.UNKNOWN.isKnown` is false;
// Avex RS has no `is_known` (it is `this != UNKNOWN`), so only the `of(empty) == Unknown` half is here.
// Rust's `LifeState` has no `isRestricted` or `loadScaleFrom`: the tests read `restricted_muscles`,
// `restricted_exercise_ids` and `layoff.load_scale_from` directly. All tests run in UTC.

use super::super::*;
use crate::library::MuscleGroup;
use crate::progression::{gap_phrase, RAMP_SCALE};
use jiff::tz::TimeZone;
use life::{rate_per_week, smoothed_latest, LifeState, WeightPhase};
use std::collections::BTreeSet;

const DAY: i64 = DAY_MS;
const NOW: i64 = 200 * DAY;

fn close(a: f64, b: f64, eps: f64) { assert!((a - b).abs() <= eps, "{a} != {b}"); }

fn session(days_ago: i64) -> SessionSnap {
    SessionSnap { started_at: NOW - days_ago * DAY, finished_at: Some(NOW - days_ago * DAY + 3_600_000), session_type: "normal".into(), ..Default::default() }
}

fn checkin(days_ago: i64, sick: bool, sore: &[MuscleGroup]) -> CheckinSnap {
    CheckinSnap { sick, sore_muscles: sore.iter().map(|m| m.code()).collect::<Vec<_>>().join(","), recorded_at: NOW - days_ago * DAY, ..Default::default() }
}

/// Kotlin's default sessions: three in the last five days.
fn usual() -> Vec<SessionSnap> { vec![session(1), session(3), session(5)] }

fn assess(sessions: &[SessionSnap], checkins: &[CheckinSnap], cardio: &[CardioSnap], restrictions: &[InjurySnap]) -> LifeState {
    life::assess(sessions, checkins, cardio, restrictions, NOW, &TimeZone::UTC)
}

fn layoff(sessions: &[SessionSnap]) -> Option<crate::progression::Layoff> { life::layoff(sessions, NOW, &TimeZone::UTC) }

fn sick_rest(days_ago: i64) -> CardioSnap {
    CardioSnap { date: NOW - days_ago * DAY, kind: "rest".into(), duration_min: 0, rest_reason: Some("sick".into()), ..Default::default() }
}

// ── Nothing happening ──

#[test]
fn ordinary_training_week_has_no_state() {
    let s = assess(&usual(), &[], &[], &[]);
    assert!(!s.sick);
    assert_eq!(s.layoff, None);
    assert!(s.sore_muscles.is_empty());
    assert!(!s.ease_off());
    close(s.load_scale(), 1.0, 0.0001);
    assert_eq!(life::explain(&s), None);
}

#[test]
fn no_sessions_at_all_is_not_a_layoff() {
    // A brand-new user hasn't taken time off, they haven't started.
    assert_eq!(layoff(&[]), None);
}

// ── Sick ──

#[test]
fn sick_checkin_sets_the_flag_and_eases_off() {
    let s = assess(&usual(), &[checkin(0, true, &[])], &[], &[]);
    assert!(s.sick);
    assert!(s.ease_off());
    assert!(life::explain(&s).unwrap().contains("unwell"));
}

#[test]
fn sick_flag_expires() {
    assert!(!assess(&usual(), &[checkin(5, true, &[])], &[], &[]).sick);
}

#[test]
fn legacy_sick_rest_day_feeds_the_same_flag() {
    // The rest-day reason predates the check-in and users still reach for it (plan M6).
    assert!(assess(&usual(), &[], &[sick_rest(1)], &[]).sick);
}

// ── Layoff ──

#[test]
fn three_weeks_away_reads_as_an_ongoing_layoff() {
    let s = assess(&[session(21), session(24)], &[], &[], &[]);
    let l = s.layoff.clone().unwrap();
    assert!(l.away);
    assert!(!l.returning);
    assert_eq!(l.days, 21);
    assert!(s.ease_off());
    assert!(life::explain(&s).unwrap().contains("3 weeks"));
    // The session about to be planned is the first one back: it eases from the start.
    close(s.load_scale(), RAMP_SCALE, 0.0001);
    assert_eq!(s.ramp_note().as_deref(), Some("first session back after 3 weeks"));
}

#[test]
fn gaps_under_three_weeks_read_in_days_and_longer_ones_in_weeks() {
    assert_eq!(gap_phrase(16), "16 days");
    assert_eq!(gap_phrase(21), "3 weeks");
    assert_eq!(gap_phrase(94), "13 weeks");
}

#[test]
fn a_short_break_is_not_a_layoff() {
    assert_eq!(layoff(&[session(6), session(9)]), None);
}

#[test]
fn first_week_back_ramps() {
    // Trained 30 and 28 days ago, then a 20-day gap, back 2 days ago.
    let s = assess(&[session(30), session(28), session(2)], &[], &[], &[]);
    let l = s.layoff.clone().unwrap();
    assert!(!l.away);
    assert!(l.returning);
    assert_eq!(l.days, 26);
    close(s.load_scale(), RAMP_SCALE, 0.0001);
    assert!(life::explain(&s).unwrap().contains("First week back"));
}

#[test]
fn the_ramp_eases_a_lift_once_not_every_session_of_the_week() {
    // Back 4 days ago after a 26-day gap, again 2 days ago.
    let s = assess(&[session(30), session(4), session(2)], &[], &[], &[]);
    let l = s.layoff.clone().unwrap();
    // A lift last trained before the gap steps down from it.
    close(l.load_scale_from(Some(NOW - 30 * DAY)), RAMP_SCALE, 0.0001);
    // One trained in a session back already carries the ease; easing it again compounded.
    close(l.load_scale_from(Some(NOW - 4 * DAY)), 1.0, 0.0001);
    close(l.load_scale_from(Some(NOW - 2 * DAY)), 1.0, 0.0001);
    // Never trained: nothing to compound, the ramp still speaks.
    close(l.load_scale_from(None), RAMP_SCALE, 0.0001);
    // Still away: every bout is from before the gap.
    let away = assess(&[session(30), session(28)], &[], &[], &[]).layoff.unwrap();
    close(away.load_scale_from(Some(NOW - 28 * DAY)), RAMP_SCALE, 0.0001);
}

#[test]
fn ramp_expires_after_a_week_of_training() {
    // Back 10 days ago after a long gap: the ramp window has passed.
    let s = assess(&[session(40), session(38), session(10), session(2)], &[], &[], &[]);
    assert!(s.layoff.as_ref().is_none_or(|l| !l.returning));
    close(s.load_scale(), 1.0, 0.0001);
}

// ── Verdict suppression ──

#[test]
fn a_window_spent_away_is_not_judged() {
    let s = assess(&[session(30), session(28), session(2)], &[], &[], &[]);
    // A decision applied just before the gap, whose 14-day window ran through it.
    let applied_at = NOW - 27 * DAY;
    assert!(life::suppresses_verdict(applied_at, applied_at + 14 * DAY, &s));
}

#[test]
fn a_window_after_the_return_is_judged_normally() {
    let s = assess(&[session(30), session(28), session(2)], &[], &[], &[]);
    let applied_at = NOW - DAY;
    assert!(!life::suppresses_verdict(applied_at, applied_at + 14 * DAY, &s));
}

#[test]
fn illness_suppresses_every_open_window() {
    let s = assess(&usual(), &[checkin(0, true, &[])], &[], &[]);
    assert!(life::suppresses_verdict(NOW - 10 * DAY, NOW + 4 * DAY, &s));
}

// ── Soreness + injury ──

#[test]
fn checkin_soreness_gates_named_muscles_only() {
    let s = assess(&usual(), &[checkin(0, false, &[MuscleGroup::Quads, MuscleGroup::Glutes])], &[], &[]);
    assert_eq!(s.sore_muscles, BTreeSet::from([MuscleGroup::Quads, MuscleGroup::Glutes]));
    // Soreness gates, it doesn't ban: that's what a restriction is for.
    assert!(!s.restricted_muscles.contains(&MuscleGroup::Quads));
}

#[test]
fn soreness_expires_within_two_days() {
    assert!(assess(&usual(), &[checkin(3, false, &[MuscleGroup::Quads])], &[], &[]).sore_muscles.is_empty());
}

#[test]
fn active_restrictions_block_their_target() {
    let restrictions = vec![
        InjurySnap { scope: "muscle".into(), target_key: MuscleGroup::Shoulders.code().into(), cleared_at: None },
        InjurySnap { scope: "exercise".into(), target_key: "ohp".into(), cleared_at: None },
        // Cleared: kept in history, no longer applied.
        InjurySnap { scope: "muscle".into(), target_key: MuscleGroup::Back.code().into(), cleared_at: Some(NOW - 10 * DAY) },
    ];
    let s = assess(&usual(), &[], &[], &restrictions);
    assert!(s.restricted_muscles.contains(&MuscleGroup::Shoulders));
    assert!(s.restricted_exercise_ids.contains("ohp"));
    assert!(!s.restricted_muscles.contains(&MuscleGroup::Back));
    assert!(life::explain(&s).is_some());
}

// ── Determinism ──

#[test]
fn deterministic() {
    let sessions = vec![session(30), session(28), session(2)];
    // Kotlin shuffles; any other order will do.
    let mut shuffled = sessions.clone();
    shuffled.reverse();
    shuffled.rotate_left(1);
    assert_ne!(sessions, shuffled);
    assert_eq!(layoff(&sessions), layoff(&shuffled));
}

// ── WeightPhaseTest: A2's bodyweight trend read. Gates first: an unsupported claim is worse than no claim ──

/// `count` weigh-ins, one every `every_days` days, drifting `per_week` lb per week.
fn series(count: i64, start_lb: f64, per_week: f64, every_days: i64, noise_lb: f64) -> Vec<WeighIn> {
    (0..count).map(|i| {
        let days = i * every_days;
        let drift = per_week * days as f64 / 7.0;
        // Deterministic saw-tooth "noise": real weigh-ins bounce; the trend must survive it.
        let noise = if i % 2 == 0 { noise_lb } else { -noise_lb };
        WeighIn { recorded_at: days * DAY, weight_lb: start_lb + drift + noise }
    }).collect()
}

/// Kotlin's defaults: 180 lb, every 3 days, no noise.
fn plain(count: i64, per_week: f64) -> Vec<WeighIn> { series(count, 180.0, per_week, 3, 0.0) }

// ── Cold start ──

#[test]
fn no_entries_is_unknown() {
    assert_eq!(WeightPhase::of(&[]), WeightPhase::Unknown);
}

#[test]
fn too_few_entries_is_unknown() {
    assert_eq!(WeightPhase::of(&plain(5, -1.5)), WeightPhase::Unknown);
}

#[test]
fn enough_entries_but_too_short_a_span_is_unknown() {
    // Six weigh-ins crammed into a week say nothing about a trend.
    assert_eq!(WeightPhase::of(&series(6, 180.0, -2.0, 1, 0.0)), WeightPhase::Unknown);
}

// ── Happy path ──

#[test]
fn steady_loss_reads_as_cut() {
    assert_eq!(WeightPhase::of(&plain(8, -1.0)), WeightPhase::Cut);
}

#[test]
fn steady_gain_reads_as_bulk() {
    assert_eq!(WeightPhase::of(&plain(8, 0.8)), WeightPhase::Bulk);
}

#[test]
fn flat_weight_reads_as_maintain() {
    assert_eq!(WeightPhase::of(&plain(8, 0.0)), WeightPhase::Maintain);
}

#[test]
fn drift_below_the_rate_reads_as_maintain() {
    // −0.2 lb/wk is water and dinner, not a deficit.
    assert_eq!(WeightPhase::of(&plain(10, -0.2)), WeightPhase::Maintain);
}

// ── Conflicting signals ──

#[test]
fn daily_noise_does_not_flip_the_trend() {
    // ±2 lb of day-to-day bounce on top of a real 1 lb/wk loss.
    assert_eq!(WeightPhase::of(&series(12, 180.0, -1.0, 3, 2.0)), WeightPhase::Cut);
}

#[test]
fn smoothed_latest_ignores_one_heavy_morning() {
    let mut spiked = plain(8, 0.0);
    spiked.push(WeighIn { recorded_at: 40 * DAY, weight_lb: 195.0 });
    let smoothed = smoothed_latest(&spiked).unwrap();
    assert!(smoothed < 183.0, "a 15 lb spike must not move the reading far");
}

#[test]
fn rate_per_week_is_null_below_three_points() {
    assert_eq!(rate_per_week(&plain(2, 0.0)), None);
}

#[test]
fn rate_per_week_recovers_the_slope() {
    let rate = rate_per_week(&plain(10, -1.0)).unwrap();
    close(rate, -1.0, 0.05);
}

// ── Determinism ──

#[test]
fn weight_phase_deterministic() {
    let s = series(9, 180.0, -1.0, 3, 1.0);
    assert_eq!(WeightPhase::of(&s), WeightPhase::of(&s));
    // Kotlin shuffles; any other order will do.
    let mut shuffled = s.clone();
    shuffled.reverse();
    shuffled.rotate_left(3);
    assert_ne!(s, shuffled);
    assert_eq!(WeightPhase::of(&s), WeightPhase::of(&shuffled));
}

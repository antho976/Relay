//! Ported from, in order:
//! - app/src/test/.../domain/adapt/RestAdvisorTest.kt
//! - app/src/test/.../domain/adapt/RestEffortPolicyTest.kt
//! - app/src/test/.../domain/adapt/RestPaceReadingTest.kt
//! - shared/src/test/.../domain/timer/RestTimerControllerTest.kt
//! - wear/src/test/.../ui/RestCountdownTest.kt
//! - app/src/test/.../ui/gym/train/RestTimerHapticCuesTest.kt
//!
//! Test names are Kotlin's in snake case.

use super::*;
use crate::library::{Difficulty, ExerciseTag, ExerciseUnit, MuscleGroup};

fn plan(id: &str, name: &str, reps: &str, muscle: MuscleGroup, tag: ExerciseTag) -> ExercisePlan {
    ExercisePlan {
        id: id.into(), name: name.into(), sets: 3, reps: reps.into(), unit: ExerciseUnit::Dumbbell, muscle,
        difficulty: Difficulty::Beginner, note: String::new(), tags: vec![tag], form_cue: None, equipment: vec![],
    }
}
fn compound_plan() -> ExercisePlan { plan("ua1", "DB Bench Press", "10-12", MuscleGroup::Chest, ExerciseTag::Compound) }
fn isolation_plan() -> ExercisePlan { plan("ua4", "DB Lateral Raise", "12-15", MuscleGroup::Shoulders, ExerciseTag::Isolation) }
fn s() -> RestSettings { RestSettings::default() }
fn event(id: &str, realized: i32) -> RestEvent { RestEvent { exercise_id: id.into(), realized_seconds: realized } }
fn tuning_for(events: &[RestEvent]) -> RestTuning {
    let plan_for = |id: &str| [compound_plan(), isolation_plan()].into_iter().find(|p| p.id == id);
    tuning(&samples(events, &s(), plan_for), &s())
}
fn rest(p: &ExercisePlan, effort: Option<Effort>, saved: Option<u32>) -> RestPrescription {
    rest_for(p, effort, saved, &RestTuning::default(), &s(), None)
}
fn rest_t(p: &ExercisePlan, t: &RestTuning) -> u32 { rest_for(p, None, None, t, &s(), None).seconds }
fn rest_p(p: &ExercisePlan, effort: Option<Effort>, saved: Option<u32>, performed: PerformedSet) -> RestPrescription {
    rest_for(p, effort, saved, &RestTuning::default(), &s(), Some(&performed))
}
fn set(reps: u32, weight: Option<f64>, reference: Option<f64>) -> PerformedSet {
    PerformedSet { reps: Some(reps), weight_lb: weight, reference_weight_lb: reference }
}

// ── RestAdvisorTest ──────────────────────────────────────────────────────────

#[test]
fn manual_override_always_wins() {
    let t = tuning_for(&vec![event("ua1", 60); 20]);
    let p = rest_for(&compound_plan(), Some(Effort::Brutal), Some(75), &t, &s(), None);
    assert_eq!(p.seconds, 75);
    assert!(p.reason.contains("custom"));
}

#[test]
fn cold_start_no_samples_uses_canonical_base() {
    let p = rest(&compound_plan(), None, None);
    assert_eq!(p.seconds, 120);
    assert!(p.reason.contains("compound base 2:00"));
}

#[test]
fn isolation_base_is_shorter() {
    let p = rest(&isolation_plan(), None, None);
    assert_eq!(p.seconds, 90);
    assert!(p.reason.contains("isolation"));
}

#[test]
fn brutal_set_adds_the_bonus_with_reason() {
    let p = rest(&compound_plan(), Some(Effort::Brutal), None);
    assert_eq!(p.seconds, 150);
    assert!(p.reason.contains("+30s after a brutal set"));
}

#[test]
fn too_few_samples_stays_untuned() {
    assert_eq!(rest_t(&compound_plan(), &tuning_for(&vec![event("ua1", 90); 7])), 120);
}

#[test]
fn enough_samples_tunes_toward_the_users_pace() {
    let p = rest_for(&compound_plan(), None, None, &tuning_for(&vec![event("ua1", 90); 8]), &s(), None);
    assert_eq!(p.seconds, 90);
    assert!(p.reason.contains("−25%") && p.reason.contains("usual rest"));
}

#[test]
fn adjustment_is_clamped_to_the_max_band() {
    let t = tuning_for(&vec![event("ua1", 45); 12]);
    assert!((t.compound.unwrap().factor - 0.60).abs() < 1e-4);
    assert_eq!(rest_t(&compound_plan(), &t), 75);
}

#[test]
fn tuned_duration_snaps_to_the_grid() {
    assert_eq!(rest_t(&compound_plan(), &tuning_for(&vec![event("ua1", 108); 8])), 105);
}

#[test]
fn insane_realized_rests_are_excluded() {
    let mut events = vec![event("ua1", 5); 8];
    events.extend(vec![event("ua1", 700); 8]);
    assert!(samples(&events, &s(), |_| Some(compound_plan())).is_empty());
}

#[test]
fn events_for_unresolvable_exercises_are_excluded() {
    assert!(samples(&vec![event("gone-from-program", 120); 8], &s(), |_| None).is_empty());
}

#[test]
fn role_buckets_are_independent() {
    assert_eq!(rest_t(&isolation_plan(), &tuning_for(&vec![event("ua1", 110); 20])), 90);
}

#[test]
fn median_resists_outliers() {
    let mut events = vec![event("ua1", 90); 8];
    events.push(event("ua1", 240));
    assert!((tuning_for(&events).compound.unwrap().factor - 0.75).abs() < 1e-4);
}

#[test]
fn same_inputs_produce_the_same_prescription() {
    let t = tuning_for(&vec![event("ua1", 90); 8]);
    assert_eq!(rest_for(&compound_plan(), Some(Effort::Brutal), None, &t, &s(), None), rest_for(&compound_plan(), Some(Effort::Brutal), None, &t, &s(), None));
}

// ── RestEffortPolicyTest ─────────────────────────────────────────────────────

fn policy_compound() -> ExercisePlan { plan("db-bench-press", "DB Bench Press", "8-12", MuscleGroup::Chest, ExerciseTag::Compound) }
fn with(p: ExercisePlan, reps: &str, tag: ExerciseTag) -> ExercisePlan { ExercisePlan { reps: reps.into(), tags: vec![tag], ..p } }

#[test]
fn ordinary_sets_use_ninety_seconds_or_two_minutes() {
    let c = policy_compound();
    assert_eq!(rest(&c, None, None).seconds, 120);
    assert_eq!(rest(&c, Some(Effort::Easy), None).seconds, 90);
    assert_eq!(rest(&c, Some(Effort::Hard), None).seconds, 135);
    assert_eq!(rest(&c, Some(Effort::Brutal), None).seconds, 150);
    assert_eq!(rest(&with(c, "8-12", ExerciseTag::Isolation), None, None).seconds, 90);
}

#[test]
fn an_easy_set_never_lengthens_a_short_rest() {
    let iso = with(policy_compound(), "8-12", ExerciseTag::Isolation);
    let short = rest_for(&iso, Some(Effort::Easy), None, &RestTuning::default(), &RestSettings { isolation_base: 45, ..s() }, None);
    assert_eq!(short.seconds, 45);
    assert!(!short.reason.contains("easy"));
    let mid = rest_for(&iso, Some(Effort::Easy), None, &RestTuning::default(), &RestSettings { isolation_base: 75, ..s() }, None);
    assert_eq!(mid.seconds, 60);
    assert!(mid.reason.contains("−15s after an easy set"));
}

#[test]
fn heavy_bonus_follows_the_set_performed_not_just_the_plan() {
    let heavy_plan = with(policy_compound(), "4-6", ExerciseTag::Compound);
    assert_eq!(rest_p(&heavy_plan, None, None, set(12, Some(100.0), Some(100.0))).seconds, 120);
    assert_eq!(rest_p(&heavy_plan, None, None, set(5, Some(100.0), Some(100.0))).seconds, 180);
    assert_eq!(rest(&heavy_plan, None, None).seconds, 180);
}

#[test]
fn light_feeler_sets_are_capped_and_never_counted_as_evidence() {
    let light = set(5, Some(50.0), Some(135.0));
    let r = rest_p(&with(policy_compound(), "4-6", ExerciseTag::Compound), None, None, light);
    assert_eq!(r.seconds, 60);
    assert!(r.light && r.reason.contains("light set"));
    let iso = with(policy_compound(), "8-12", ExerciseTag::Isolation);
    assert_eq!(rest_p(&iso, None, None, light).seconds, 60);
    assert_eq!(rest_p(&iso, Some(Effort::Hard), None, light).seconds, 75);
    let c = policy_compound();
    assert!(!rest_p(&c, None, None, set(8, Some(50.0), None)).light);
    assert!(!rest_p(&c, None, None, set(8, None, Some(135.0))).light);
    assert_eq!(rest_p(&c, None, None, set(8, Some(85.0), Some(135.0))).seconds, 120);
    assert_eq!(rest_p(&c, None, Some(200), light).seconds, 200);
}

/// The SessionEstimate half of this test is `session`'s; repeated here through [`rest_for`].
#[test]
fn heavy_bonus_requires_low_rep_compound_and_never_parses_seconds_as_reps() {
    let c = policy_compound();
    assert_eq!(rest(&with(c.clone(), "4-6", ExerciseTag::Compound), None, None).seconds, 180);
    for reps in ["6-10", "8-12", "5-10s", "5/leg", "AMRAP"] {
        assert_eq!(rest(&with(c.clone(), reps, ExerciseTag::Compound), None, None).seconds, 120, "{reps}");
    }
    assert_eq!(rest(&with(c, "4-6", ExerciseTag::Isolation), None, None).seconds, 90);
}

#[test]
fn slow_logging_cannot_inflate_rest_and_explicit_overrides_win() {
    let slow = RestTuning { compound: Some(RoleTuning { factor: 1.4, samples: 30 }), isolation: None };
    let c = policy_compound();
    assert_eq!(rest_t(&c, &slow), 120);
    assert_eq!(rest_for(&c, Some(Effort::Brutal), Some(90), &slow, &s(), None).seconds, 90);
    assert_eq!(rest_for(&c, None, None, &RestTuning::default(), &RestSettings { compound_base: 240, ..s() }, None).seconds, 240);
}

#[test]
fn latest_set_effort_overrides_exercise_rating_without_inventing_missing_effort() {
    assert_eq!(effort_for_set(Some(10.0), Some("easy"), Some(Effort::Easy)), Some(Effort::Brutal));
    assert_eq!(effort_for_set(Some(9.0), None, None), Some(Effort::Hard));
    assert_eq!(effort_for_set(Some(7.0), None, None), Some(Effort::Easy));
    assert_eq!(effort_for_set(Some(8.0), Some("hard"), None), Some(Effort::JustRight));
    assert_eq!(effort_for_set(Some(f64::NAN), Some("hard"), None), Some(Effort::Hard));
    assert_eq!(effort_for_set(None, None, None), None);
}

// ── RestPaceReadingTest ──────────────────────────────────────────────────────

fn rt(c: Option<(f64, u32)>, i: Option<(f64, u32)>) -> RestTuning {
    let r = |x: Option<(f64, u32)>| x.map(|(factor, samples)| RoleTuning { factor, samples });
    RestTuning { compound: r(c), isolation: r(i) }
}

#[test]
fn nothing_until_a_role_has_enough_rests() {
    assert_eq!(pace_reading(&rt(Some((0.8, 3)), None), &s()), None);
    assert_eq!(pace_reading(&RestTuning::default(), &s()), None);
}

#[test]
fn a_shorter_pace_reads_as_the_time_the_timer_now_runs() {
    assert_eq!(pace_reading(&rt(Some((0.875, 20)), Some((0.8, 12))), &s()).unwrap(),
        "Your pace so far: compounds about 1:45, isolations about 1:15, from 32 rests.");
}

#[test]
fn a_longer_pace_keeps_the_full_base_since_the_timer_only_shortens() {
    assert_eq!(pace_reading(&rt(Some((1.3, 10)), None), &RestSettings { compound_base: 150, ..s() }).unwrap(),
        "Your pace so far: compounds the full 2:30, from 10 rests.");
}

#[test]
fn the_count_covers_only_the_roles_shown() {
    assert_eq!(pace_reading(&rt(Some((0.875, 20)), Some((0.8, 3))), &s()).unwrap(), "Your pace so far: compounds about 1:45, from 20 rests.");
}

// ── RestTimerControllerTest ──────────────────────────────────────────────────

#[test]
fn start_sets_full_remaining_and_running() {
    let t = RestTimer::start(0, 150);
    assert_eq!((t.total_seconds, t.remaining_seconds(0), t.is_paused()), (150, 150, false));
}

#[test]
fn pause_reflects_elapsed_time() {
    let t = RestTimer::start(0, 150).pause(30_000);
    assert_eq!(t.remaining_seconds(30_000), 120);
    assert!(t.is_paused());
}

#[test]
fn paused_timer_does_not_count_down_while_clock_moves() {
    assert_eq!(RestTimer::start(0, 150).pause(30_000).remaining_seconds(90_000), 120);
}

#[test]
fn resume_continues_from_frozen_value() {
    let t = RestTimer::start(0, 150).pause(30_000).resume(90_000).unwrap().pause(100_000);
    assert_eq!(t.remaining_seconds(100_000), 110);
}

#[test]
fn add_seconds_while_running_extends_remaining() {
    assert_eq!(RestTimer::start(0, 150).add_seconds(30_000, 30).pause(30_000).remaining_seconds(30_000), 150);
}

#[test]
fn add_seconds_while_paused_resumes_and_adds() {
    let t = RestTimer::start(0, 60).pause(20_000).add_seconds(20_000, 30);
    assert!(!t.is_paused());
    assert_eq!(t.pause(20_000).remaining_seconds(20_000), 70);
}

#[test]
fn reset_restores_total_and_pauses() {
    let t = RestTimer::start(0, 150).reset();
    assert_eq!(t.remaining_seconds(50_000), 150);
    assert!(t.is_paused());
}

/// Kotlin `stopClearsState` and `controlsAreNoOpsWhenNoTimerRunning`: no timer is the caller's
/// `None`, so there is nothing to port but the resume-at-zero stop.
#[test]
fn resume_on_a_finished_rest_stops_it() {
    assert_eq!(RestTimer::start(0, 60).resume(61_000), None);
    assert_eq!(RestTimer::start(0, 60).pause(61_000).resume(70_000), None);
}

#[test]
fn remaining_never_goes_negative() {
    assert_eq!(RestTimer::start(0, 60).pause(90_000).remaining_seconds(90_000), 0);
    assert!(RestTimer::start(0, 60).is_finished(90_000));
}

/// The wall clock is not an input at all; only the caller's monotonic instant moves the rest.
#[test]
fn wall_clock_correction_does_not_affect_the_countdown() {
    assert_eq!(RestTimer::start(0, 150).pause(20_000).remaining_seconds(20_000), 130);
}

#[test]
fn countdown_still_reaches_zero_on_real_elapsed_time() {
    let t = RestTimer::start(0, 150).pause(0).resume(0).unwrap();
    assert_eq!(t.pause(151_000).remaining_seconds(151_000), 0);
}

#[test]
fn restore_rebuilds_a_running_timer_from_what_was_left() {
    let t = RestTimer::restore(0, 150, 40, false).unwrap();
    assert_eq!((t.total_seconds, t.remaining_seconds(0), t.is_paused()), (150, 40, false));
}

#[test]
fn restore_keeps_a_paused_timer_frozen() {
    let t = RestTimer::restore(0, 150, 40, true).unwrap();
    assert_eq!(t.remaining_seconds(30_000), 40);
    assert!(t.is_paused());
}

#[test]
fn restore_refuses_a_timer_with_nothing_left_to_run() {
    assert_eq!(RestTimer::restore(0, 150, 0, false), None);
    assert_eq!(RestTimer::restore(0, 0, 40, false), None);
    assert_eq!(RestTimer::restore(0, -5, -5, false), None);
}

/// Kotlin `restoreNeverReplacesALiveTimer` is the caller's `if timer.is_none()`; not ported.
#[test]
fn a_restored_remainder_never_exceeds_its_total() {
    let t = RestTimer::restore(0, 60, 90, true).unwrap();
    assert!(t.total_seconds >= t.remaining_seconds(0));
}

// Avex RS: the controls as values.

#[test]
fn take_thirty_clamps_at_zero_and_ends_the_rest() {
    let t = RestTimer::start(0, 60).add_seconds(40_000, -NUDGE_SECONDS);
    assert!(t.is_finished(40_000));
    // +30 after that starts a fresh 30 from now, as Kotlin's paused-at-zero branch does.
    assert_eq!(t.add_seconds(45_000, NUDGE_SECONDS).remaining_seconds(45_000), 30);
    assert_eq!(RestTimer::start(0, 60).pause(40_000).add_seconds(40_000, -30).remaining_seconds(40_000), 0);
}

#[test]
fn presets_restart_rather_than_add() {
    assert_eq!(PRESETS.map(|p| mm_ss(p as i64)), ["1:00", "1:30", "2:00", "3:00", "5:00"]);
    let t = RestTimer::start(120_000, PRESETS[4]);
    assert_eq!((t.total_seconds, t.remaining_seconds(120_000)), (300, 300));
}

#[test]
fn reprice_keeps_elapsed_time_and_a_pause() {
    let t = RestTimer::start(0, 120).reprice(30_000, 15);
    assert_eq!(t.remaining_seconds(30_000), 105);
    let p = RestTimer::start(0, 120).pause(30_000).reprice(30_000, -30);
    assert!(p.is_paused());
    assert_eq!(p.remaining_seconds(99_000), 60);
    let done = RestTimer::start(0, 60);
    assert_eq!(done.reprice(70_000, 30), done);
}

#[test]
fn ring_and_payload_from_the_owner_timer() {
    let t = RestTimer::start(0, 150);
    assert!((t.ring_progress(75_000) - 0.5).abs() < 1e-4);
    assert_eq!(t.ms_until_next_tick(400), 600);
    let p = t.payload(10_000, 1_000_000);
    assert_eq!(watch_remaining_seconds(&p, 5_000, 5_000), 140);
}

// ── RestCountdownTest ────────────────────────────────────────────────────────

fn timer() -> TimerPayload {
    TimerPayload { end_at_ms: 1_150_000, total_seconds: 150, paused: false, paused_remaining_seconds: 0, published_at_ms: 1_000_000 }
}

#[test]
fn counts_down_from_how_long_was_left_when_the_phone_published() {
    assert_eq!(watch_remaining_seconds(&timer(), 5_000, 5_000), 150);
}

#[test]
fn local_elapsed_time_is_what_drains_the_countdown() {
    assert_eq!(watch_remaining_seconds(&timer(), 15_000, 5_000), 140);
    assert_eq!(watch_remaining_seconds(&timer(), 95_000, 5_000), 60);
}

#[test]
fn clock_skew_between_the_two_devices_does_not_change_the_reading() {
    let hour = 3_600_000;
    for off in [0, -hour, hour] { assert_eq!(watch_remaining_seconds(&timer(), 1_000_000 + off, 1_000_000 + off), 150); }
}

#[test]
fn a_phone_too_old_to_send_published_at_falls_back_to_the_raw_instant() {
    let legacy = TimerPayload { published_at_ms: 0, ..timer() };
    assert_eq!(watch_remaining_seconds(&legacy, 1_000_000, 1_000_000), 150);
    assert_eq!(watch_remaining_seconds(&legacy, 1_060_000, 1_000_000), 90);
}

#[test]
fn apart_second_reads_as_a_whole_second_remaining() {
    assert_eq!(watch_remaining_seconds(&TimerPayload { end_at_ms: 1_000_200, ..timer() }, 5_000, 5_000), 1);
}

#[test]
fn an_exactly_expired_timer_reads_zero() {
    assert_eq!(watch_remaining_seconds(&TimerPayload { end_at_ms: 1_000_000, ..timer() }, 5_000, 5_000), 0);
}

#[test]
fn an_overrun_timer_floors_at_zero_rather_than_going_negative() {
    assert_eq!(watch_remaining_seconds(&timer(), 300_000, 5_000), 0);
}

#[test]
fn a_paused_timer_holds_the_value_frozen_at_pause() {
    let p = TimerPayload { paused: true, paused_remaining_seconds: 42, ..timer() };
    assert_eq!(watch_remaining_seconds(&p, 5_000, 5_000), 42);
    assert_eq!(watch_remaining_seconds(&p, 999_000, 5_000), 42);
}

#[test]
fn a_negative_paused_remainder_is_floored_rather_than_rendered() {
    assert_eq!(watch_remaining_seconds(&TimerPayload { paused: true, paused_remaining_seconds: -65, ..timer() }, 5_000, 5_000), 0);
}

#[test]
fn the_ring_is_full_at_the_start_and_empty_at_zero() {
    assert_eq!(ring_progress(150, 150), 1.0);
    assert_eq!(ring_progress(75, 150), 0.5);
    assert_eq!(ring_progress(0, 150), 0.0);
}

#[test]
fn an_unknown_total_draws_an_empty_ring_rather_than_nan() {
    assert_eq!(ring_progress(30, 0), 0.0);
    assert_eq!(ring_progress(30, -1), 0.0);
}

#[test]
fn tapping_plus30_before_the_phone_republishes_cannot_overfill_the_ring() { assert_eq!(ring_progress(180, 150), 1.0); }

#[test]
fn formats_as_minutes_and_zero_padded_seconds() {
    assert_eq!([150, 7, 0, 60, 605].map(mm_ss), ["2:30", "0:07", "0:00", "1:00", "10:05"]);
}

// `formattingIsIndependentOfTheDeviceLocale`: Rust's formatting has no locale; nothing to port.

#[test]
fn a_negative_input_never_renders_a_signed_figure() { assert_eq!(mm_ss(-65), "0:00"); }

#[test]
fn the_tick_lands_on_the_boundary_the_figure_actually_changes_at() {
    assert_eq!(watch_ms_until_next_tick(&timer(), 5_400, 5_000), 600);
    assert_eq!(watch_ms_until_next_tick(&timer(), 5_999, 5_000), 1);
}

#[test]
fn a_whole_second_remaining_waits_a_full_second_rather_than_not_at_all() {
    assert_eq!(watch_ms_until_next_tick(&timer(), 6_000, 5_000), TICK_MS);
}

#[test]
fn every_tick_is_at_most_one_second_and_at_least_one() {
    for elapsed in (0..=2_500).step_by(37) {
        let wait = watch_ms_until_next_tick(&timer(), 5_000 + elapsed, 5_000);
        assert!((1..=TICK_MS).contains(&wait), "elapsed {elapsed} gave {wait}");
    }
}

#[test]
fn a_paused_or_finished_timer_still_ticks_slowly_for_the_row_under_it() {
    assert_eq!(watch_ms_until_next_tick(&TimerPayload { paused: true, paused_remaining_seconds: 40, ..timer() }, 5_000, 5_000), TICK_MS);
    assert_eq!(watch_ms_until_next_tick(&timer(), 900_000, 5_000), TICK_MS);
}

// ── RestTimerHapticCuesTest ──────────────────────────────────────────────────
// Its three strength tests (off / light-medium-strong / strong vs medium) test the haptic
// constants, which are Android's; not ported.

#[test]
fn a_full_rest_plays_exactly_one_cue_per_threshold() {
    let mut c = RestCues::new(None, false);
    let mut events = Vec::new();
    for s in (1..=30).rev() { events.extend(c.advance(Some(s), false)); }
    events.extend(c.advance(Some(0), true));
    assert_eq!(events, vec![RestCue::CountdownTick, RestCue::Finished]);
}

#[test]
fn seeding_at_the_threshold_does_not_replay_it() {
    let mut at_ten = RestCues::new(Some(10), false);
    assert!(at_ten.advance(Some(10), false).is_empty());
    assert!(at_ten.advance(Some(9), false).is_empty());
    let mut finished = RestCues::new(Some(0), true);
    assert!(finished.advance(Some(0), true).is_empty());
}

#[test]
fn a_rest_that_starts_inside_the_window_never_warns() {
    let mut c = RestCues::new(None, false);
    for s in (1..=8).rev() { assert!(c.advance(Some(s), false).is_empty()); }
}

#[test]
fn a_skipped_tick_still_counts_as_one_crossing() {
    let mut c = RestCues::new(Some(12), false);
    assert_eq!(c.advance(Some(9), false), vec![RestCue::CountdownTick]);
    assert!(c.advance(Some(5), false).is_empty());
}

#[test]
fn adding_time_and_coming_back_down_warns_again() {
    let mut c = RestCues::new(Some(11), false);
    assert_eq!(c.advance(Some(10), false).len(), 1);
    assert!(c.advance(Some(40), false).is_empty());
    for s in (11..=39).rev() { assert!(c.advance(Some(s), false).is_empty()); }
    assert_eq!(c.advance(Some(10), false), vec![RestCue::CountdownTick]);
}

#[test]
fn a_new_rest_after_a_finished_one_completes_again() {
    let mut c = RestCues::new(Some(0), true);
    assert!(c.advance(None, false).is_empty());
    assert!(c.advance(Some(60), false).is_empty());
    assert_eq!(c.advance(Some(0), true), vec![RestCue::Finished]);
}

/// The timer's own readings drive the cues the same way: a 30 s rest read every second.
#[test]
fn the_timer_feeds_the_cues() {
    let t = RestTimer::start(0, 30);
    let mut c = RestCues::new(None, false);
    let mut events = Vec::new();
    for ms in (0..=31_000).step_by(1000) { events.extend(c.advance(Some(t.remaining_seconds(ms)), t.is_finished(ms))); }
    assert_eq!(events, vec![RestCue::CountdownTick, RestCue::Finished]);
}

/// Three decisions for the report.
#[test]
fn example_reason_lines() {
    let bench = with(policy_compound(), "8-10", ExerciseTag::Compound);
    assert_eq!(rest(&bench, Some(Effort::Hard), None).reason, "compound base 2:00 · +15s after a hard set");
    let heavy = with(policy_compound(), "4-6", ExerciseTag::Compound);
    assert_eq!(rest_p(&heavy, None, None, set(8, Some(10.0), Some(20.0))).reason,
        "compound base 2:00 · light set (≤60% of your working weight) · capped at 1:00");
    let t = tuning_for(&vec![event("ua4", 70); 9]);
    assert_eq!(rest_for(&isolation_plan(), Some(Effort::Easy), None, &t, &s(), None),
        RestPrescription { seconds: 60, reason: "isolation base 1:30 · −22% to match your usual rest (from 9 rests logged) · −15s after an easy set".into(), light: false });
}

// ── The boot clock and the wall clock (Avex RS; no Kotlin counterpart) ───────

/// Booted at wall 1_000_000_000 ms; `boot` ms after the boot.
fn at(booted: i64, boot: i64) -> Clocks { Clocks { boot_ms: boot, wall_ms: booted + boot } }

#[test]
fn a_rest_that_spans_a_sleep_ends_on_time() {
    // 2:00 from boot 50 s; the phone sleeps from 60 s to 170 s. The boot clock counts the sleep,
    // so at 170 s it reads over, and at 169 s it reads one second left.
    let b = 1_000_000_000;
    let t = RestTimer::start(50_000, 120);
    let saved = t.ends_wall(at(b, 60_000));
    let back = t.reclock(Some(saved), at(b, 169_000));
    assert_eq!(back, t, "the same boot keeps the end as it was");
    assert_eq!(back.remaining_seconds(169_000), 1);
    assert!(back.is_finished(170_000));
}

#[test]
fn a_rest_restored_after_a_reboot_reads_its_time_left_through_the_wall_clock() {
    let b = 1_000_000_000;
    // Set at boot 3_600 s with 90 s to go; saved with its wall end.
    let t = RestTimer::start(3_600_000 - 30_000, 120);
    let wall_end = t.ends_wall(at(b, 3_600_000));
    assert_eq!(wall_end, b + 3_690_000);
    // The phone restarts 40 s later and the app is back 5 s after the new boot: 45 s left.
    let after = Clocks { boot_ms: 5_000, wall_ms: b + 3_640_000 + 5_000 };
    let back = t.reclock(Some(wall_end), after);
    assert_eq!(back.remaining_ms(after.boot_ms), 45_000);
    assert_eq!(back.total_seconds, 120);
    // Back two minutes after the end instead: over, not negative.
    let late = Clocks { boot_ms: 20_000, wall_ms: b + 3_690_000 + 120_000 };
    let back = t.reclock(Some(wall_end), late);
    assert!(back.is_finished(late.boot_ms));
    assert_eq!(back.remaining_seconds(late.boot_ms), 0);
}

#[test]
fn a_wall_clock_set_backwards_cannot_make_a_rest_longer_than_its_total() {
    let b = 1_000_000_000;
    let t = RestTimer::start(100_000, 90);
    let wall_end = t.ends_wall(at(b, 100_000));
    // The wall clock goes back an hour (same boot): the boot moment seems to move, so the wall is
    // read, and an hour more is clamped to the 90 s total.
    let set_back = Clocks { boot_ms: 110_000, wall_ms: b + 110_000 - 3_600_000 };
    let back = t.reclock(Some(wall_end), set_back);
    assert_eq!(back.remaining_seconds(set_back.boot_ms), 90);
    // After a reboot with the wall clock wrong by a day backwards: still at most the total.
    let wrong = Clocks { boot_ms: 1_000, wall_ms: b - 86_400_000 };
    assert_eq!(t.reclock(Some(wall_end), wrong).remaining_seconds(1_000), 90);
}

#[test]
fn a_small_wall_correction_keeps_the_boot_end_and_a_paused_rest_is_untouched() {
    let b = 1_000_000_000;
    let t = RestTimer::start(100_000, 90).add_seconds(100_000, 30);
    let wall_end = t.ends_wall(at(b, 100_000));
    // NTP moves the wall 2 s: the boot clock's end stands, +30 s included (120 s left).
    let nudged = Clocks { boot_ms: 100_000, wall_ms: b + 100_000 + 2_000 };
    assert_eq!(t.reclock(Some(wall_end), nudged).remaining_seconds(100_000), 120);
    let p = RestTimer::start(100_000, 90).pause(130_000);
    assert_eq!(p.reclock(Some(0), Clocks { boot_ms: 1, wall_ms: 5 }), p);
}

#[test]
fn a_row_without_a_wall_end_is_trusted_to_this_boot_up_to_its_total() {
    let t = RestTimer { total_seconds: 60, end_at_ms: 10_000_000, paused_remaining: None };
    let now = Clocks { boot_ms: 2_000, wall_ms: 1_000_000 };
    assert_eq!(t.reclock(None, now).remaining_seconds(2_000), 60);
    let t = RestTimer::start(1_000, 60);
    assert_eq!(t.reclock(None, now), t);
}

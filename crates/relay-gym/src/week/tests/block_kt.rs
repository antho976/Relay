// Ported from the Kotlin test domain/coach/BlockPlannerTest.kt: 26 of 26 ported, 1 of them `#[ignore]`d
// (the locale-digit read-back, which the Rust `week_start` does not do). Kotlin's names in snake case.
// `BlockPlanner.start`'s `intent` has no Kotlin default worth testing here, so the helpers pass
// `block::DEFAULT_INTENT`; `trainedInWeek` defaults to every week trained, as in Kotlin.

use super::super::*;
use crate::progression::{composed_load_scale, AdaptThresholds, BlockPhase, MAX_COMPOSED_SCALE, MIN_COMPOSED_SCALE};
use block::{advance, Block};
use jiff::civil::date;
use std::collections::BTreeSet;

const NOW: i64 = 1_000_000;

fn close(a: f64, b: f64) { assert!((a - b).abs() < 1e-9, "{a} != {b}"); }

fn start(weeks: i32) -> Block { block::start(NOW, "2026-W01", weeks, block::DEFAULT_INTENT) }

fn adv(b: &Block, week: &str, now: i64, fatigue: i32) -> Block {
    advance(b, week, now, fatigue, &AdaptThresholds::default(), &|_| true)
}

fn week(i: i64) -> String { format!("2026-W{i:02}") }

/// Walk the block forward `n` weeks, one ISO week at a time.
fn walk(block: &Block, n: i64, fatigue: i32) -> Block {
    let mut b = block.clone();
    for i in 2..=(n + 1) { b = adv(&b, &week(i), NOW + i * 1000, fatigue); }
    b
}

// ── Starting ──

#[test]
fn a_new_block_starts_accumulating_at_week_one() {
    let b = start(5);
    assert_eq!(b.phase, BlockPhase::Accumulate);
    assert_eq!(b.week_index, 1);
    assert!(b.is_active());
}

#[test]
fn an_absurdly_short_block_is_clamped_to_something_expressible() {
    assert_eq!(start(1).planned_weeks, block::MIN_WEEKS);
}

// ── Advancing ──

#[test]
fn advancing_twice_in_one_week_moves_nothing() {
    let b = start(5);
    let once = adv(&b, "2026-W02", NOW, 0);
    let twice = adv(&once, "2026-W02", NOW, 0);
    assert_eq!(once, twice);
}

#[test]
fn a_five_week_block_runs_build_intensify_peak_deload() {
    let mut b = start(5);
    assert_eq!(b.phase, BlockPhase::Accumulate);
    b = adv(&b, "2026-W02", NOW, 0);
    assert_eq!(b.phase, BlockPhase::Accumulate); // week 2
    b = adv(&b, "2026-W03", NOW, 0);
    assert_eq!(b.phase, BlockPhase::Intensify); // week 3
    b = adv(&b, "2026-W04", NOW, 0);
    assert_eq!(b.phase, BlockPhase::Peak); // week 4
    b = adv(&b, "2026-W05", NOW, 0);
    assert_eq!(b.phase, BlockPhase::Deload); // week 5
}

#[test]
fn the_block_ends_after_its_deload_week() {
    let deloaded = walk(&start(5), 4, 0);
    assert_eq!(deloaded.phase, BlockPhase::Deload);
    let ended = adv(&deloaded, "2026-W07", NOW, 0);
    assert!(!ended.is_active());
    assert!(ended.ended_at.is_some());
}

#[test]
fn weeks_away_are_caught_up_not_collapsed_into_one() {
    // Three unopened weeks used to advance the block by one, so "Deload in N weeks" was wrong by
    // however long the user was away.
    let b = adv(&start(6), "2026-W04", NOW, 0);
    assert_eq!(b.week_index, 4);
}

#[test]
fn weeks_with_no_training_hold_the_block() {
    // Trained W01, then away W02 and W03, back in W04. Only W01 was a training week, so the
    // block moves one step, not three: coming back must not land on the test week.
    let mon_w01 = date(2025, 12, 29);
    let t = AdaptThresholds::default();
    let b = advance(&start(5), "2026-W04", NOW, 0, &t, &|d| d == mon_w01);
    assert_eq!(b.week_index, 2);
    assert_eq!(b.phase, BlockPhase::Accumulate);
    assert_eq!(b.last_advanced_week, "2026-W04");
    // And the held weeks are not re-counted on the next pass.
    assert_eq!(b, advance(&b, "2026-W04", NOW, 0, &t, &|_| false));
}

#[test]
fn a_layoff_past_accumulate_starts_the_build_over_instead_of_returning_on_the_test_week() {
    // In Intensify (week 3), one session that week steps the block to Peak; then three weeks
    // away. Holding alone would open the first week back on "Test week".
    let intensifying = walk(&start(5), 2, 0);
    assert_eq!(intensifying.phase, BlockPhase::Intensify);
    let mon_w03 = date(2026, 1, 12);
    let t = AdaptThresholds::default();
    let back = advance(&intensifying, "2026-W07", NOW, 0, &t, &|d| d == mon_w03);
    assert!(back.is_active());
    assert_eq!(back.phase, BlockPhase::Accumulate);
    assert_eq!(back.week_index, 1);
    assert_eq!(back.last_advanced_week, "2026-W07");
    // A single missed week is a week off, not a layoff: the block holds where it was.
    let one_off = advance(&intensifying, "2026-W05", NOW, 0, &t, &|d| d == mon_w03);
    assert_eq!(one_off.phase, BlockPhase::Peak);
}

#[test]
fn a_missed_deload_week_still_serves_the_deload() {
    // Rest is what a deload week asks for, so missing it does not hold the block in it forever.
    let deloading = walk(&start(5), 4, 0);
    assert_eq!(deloading.phase, BlockPhase::Deload);
    let ended = advance(&deloading, "2026-W06", NOW, 0, &AdaptThresholds::default(), &|_| false);
    assert!(!ended.is_active());
}

#[test]
fn an_earlier_week_never_rewinds_the_block() {
    let b = adv(&start(5), "2026-W03", NOW, 0);
    assert_eq!(b, adv(&b, "2026-W02", NOW, 0));
}

// ── Fatigue still speaks ──

#[test]
fn real_fatigue_pulls_the_deload_forward() {
    // Week 3 of 6 with a fatigue score over the threshold: the schedule bends to the body.
    let b = walk(&start(6), 1, 0);
    let early = adv(&b, "2026-W04", NOW, 6);
    assert_eq!(early.phase, BlockPhase::Deload);
}

#[test]
fn fatigue_cannot_deload_the_first_weeks() {
    // A block that deloads in week two isn't a block; the tripwire waits for real history.
    let early = adv(&start(6), "2026-W02", NOW, 9);
    assert_eq!(early.phase, BlockPhase::Accumulate);
}

#[test]
fn quiet_fatigue_lets_the_schedule_run() {
    let b = walk(&start(6), 2, 1);
    assert_eq!(b.phase, BlockPhase::Accumulate);
}

// ── Readouts ──

#[test]
fn weeks_to_deload_counts_down_and_bottoms_out_at_zero() {
    assert_eq!(block::weeks_to_deload(&start(5)), 4);
    assert_eq!(block::weeks_to_deload(&walk(&start(5), 4, 0)), 0);
}

#[test]
fn every_phase_describes_itself_in_plain_words() {
    let mut b = start(5);
    let mut seen = BTreeSet::new();
    for it in 0..5 {
        seen.insert(block::describe(&b));
        b = adv(&b, &week(it + 2), NOW, 0);
    }
    // Five distinct lines from five weeks: the phase changes AND the deload countdown moves,
    // so no two weeks read identically.
    assert_eq!(seen.len(), 5, "every week reads differently");
    assert!(seen.iter().all(|s| !s.trim().is_empty() && !s.contains("null")));
    assert!(seen.iter().any(|s| s.contains("Deload week")), "the deload week says so");
    assert!(seen.iter().any(|s| s.contains("Deload in")), "the countdown is stated");
}

#[test]
fn peak_is_the_test_week() {
    let peak = walk(&start(5), 3, 0);
    assert_eq!(peak.phase, BlockPhase::Peak);
    assert!(block::is_test_week(&peak));
    assert!(!block::is_test_week(&start(5)));
}

#[test]
fn phases_carry_their_own_ambition() {
    assert!(BlockPhase::Deload.progression_scale() < 1.0);
    assert!(BlockPhase::Peak.progression_scale() > 1.0);
    assert!(planner::volume_delta(BlockPhase::Accumulate) > 0);
    assert!(planner::volume_delta(BlockPhase::Deload) < 0);
}

// ── Determinism ──

#[test]
fn deterministic() {
    let b = start(5);
    assert_eq!(adv(&b, "2026-W02", NOW, 0), adv(&b, "2026-W02", NOW, 0));
}

// ── Entering the deload week is the moment the deload is served ──

#[test]
fn stepping_into_the_deload_week_enters_deload() {
    let peak = walk(&start(5), 3, 0);
    assert_eq!(peak.phase, BlockPhase::Peak);
    let deload = adv(&peak, "2026-W05", NOW, 0);
    assert_eq!(deload.phase, BlockPhase::Deload);
    assert!(block::enters_deload(&peak, &deload));
}

#[test]
fn a_building_week_or_a_week_already_deloading_enters_nothing() {
    let b = start(5);
    assert!(!block::enters_deload(&b, &adv(&b, "2026-W02", NOW, 0)));
    let deloading = walk(&start(5), 4, 0);
    assert!(!block::enters_deload(&deloading, &deloading));
}

#[test]
fn catching_up_past_the_deload_week_misses_it() {
    // A long absence steps through the deload week and ends the block in one advance: the week
    // is gone, so generating a deload for it now would be a deload nobody scheduled.
    let peak = walk(&start(5), 3, 0);
    let ended = adv(&peak, "2026-W09", NOW, 0);
    assert!(!ended.is_active());
    assert!(!block::enters_deload(&peak, &ended));
}

// ── H-02: the phase reaching the weight on the bar ──

// `progressionScale` existed and nothing read it, so a phase changed the plan's set counts and
// the served deload week and never the load: the same bout got the same target in Accumulate,
// Intensify, Peak and Deload. This is the composition both the per-set suggestion and the
// pre-session brief now scale by.

#[test]
fn no_block_leaves_todays_scale_exactly_as_it_was() {
    // The majority case, and the one that must not move: most sessions have no block.
    close(composed_load_scale(None, 1.0), 1.0);
    close(composed_load_scale(None, 0.94), 0.94);
    close(composed_load_scale(None, 1.06), 1.06);
}

#[test]
fn the_phase_moves_the_load_even_on_an_otherwise_neutral_day() {
    assert!(composed_load_scale(Some(BlockPhase::Deload), 1.0) < 1.0);
    assert!(composed_load_scale(Some(BlockPhase::Peak), 1.0) > 1.0);
    close(composed_load_scale(Some(BlockPhase::Accumulate), 1.0), 1.0); // accumulate is the baseline, not a nudge
}

#[test]
fn the_two_signals_cannot_compound_into_a_cut_or_jump_neither_asked_for() {
    // A deload week met by low readiness, and a peak week met by high readiness.
    close(composed_load_scale(Some(BlockPhase::Deload), 0.90), MIN_COMPOSED_SCALE);
    close(composed_load_scale(Some(BlockPhase::Peak), 1.10), MAX_COMPOSED_SCALE);
    // Inside the band both signals still count.
    close(composed_load_scale(Some(BlockPhase::Deload), 1.05), 0.85 * 1.05);
}

// ── Locale digits (audit 2026-09-26, 10) ──

#[test]
fn week_ids_are_ascii_in_every_locale() {
    // Rust formats with no locale at all, so there is nothing to loop over: the id is ASCII.
    let id = week_id_of(date(2026, 6, 29));
    assert_eq!(id, "2026-W27");
    assert!(id.is_ascii());
}

#[test]
#[ignore = "Kotlin's weekStart reads digits in any script (Character.digit), Rust's week_start is ASCII-only; Avex RS only ever stores ASCII ids"]
fn a_block_stored_with_locale_digits_still_advances() {
    // What an ar-EG build wrote: "٢٠٢٦-W٠١". It used to parse as nothing, so no week ever elapsed.
    let stored = block::start(NOW, "\u{0662}\u{0660}\u{0662}\u{0666}-W\u{0660}\u{0661}", block::DEFAULT_WEEKS, block::DEFAULT_INTENT);
    let b = adv(&stored, "2026-W03", NOW + 1, 0);
    assert_eq!(b.week_index, 3);
}

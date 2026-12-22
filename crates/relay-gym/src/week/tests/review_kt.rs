// Ported from the Kotlin test domain/coach/WeeklyReviewTest.kt: 9 of 9 ported.
// Week start pinned to day 56 (a Monday, 00:00 UTC); last week = days 49-55.

use super::super::review::{self, Review};
use super::super::*;
use crate::progression::{AdaptThresholds, Bout, EffortRating, ProgSet};
use jiff::tz::TimeZone;

const DAY: i64 = DAY_MS;
const WEEK_START: i64 = 56 * DAY;
const NOW: i64 = 56 * DAY + 3_600_000;

fn session(start_day: i64, volume: f64) -> SessionSnap {
    SessionSnap { started_at: start_day * DAY, finished_at: Some(start_day * DAY + 3_600_000), total_volume_lb: Some(volume),
        session_type: "normal".into(), ..Default::default() }
}

fn bout(start_day: i64, weight: f64) -> Bout {
    Bout::new(start_day * DAY, Some(EffortRating::JustRight), vec![ProgSet::new(Some(weight), 8)])
}

fn snapshot(sessions: Vec<SessionSnap>, history: Vec<(&str, Vec<Bout>)>) -> Snapshot {
    let mut s = Snapshot::new(NOW, TimeZone::UTC);
    s.sessions = sessions;
    s.history = history.into_iter().map(|(k, v)| (k.to_string(), v)).collect();
    s
}

/// `count` sessions one day apart starting at `first_day`: the first session anchors the block.
fn block_sessions(first_day: i64, count: i64) -> Vec<SessionSnap> { (0..count).map(|i| session(first_day + i, 1000.0)).collect() }

/// `WeeklyReview.assemble(s, weekStart, sessionsTarget = 4, hasDeloadShadow)`, no block, default thresholds.
fn assemble(s: &Snapshot, has_deload_shadow: bool) -> Review { review::assemble(s, WEEK_START, 4, has_deload_shadow, None, &AdaptThresholds::default()) }

#[test]
fn counts_sessions_and_volume_per_week_window() {
    let s = snapshot(vec![
        session(43, 800.0),  // prior week
        session(45, 800.0),  // prior week
        session(50, 1000.0), // last week
        session(52, 1000.0), // last week
        session(54, 1000.0), // last week
    ], vec![]);
    let r = assemble(&s, false);
    assert_eq!(r.sessions_last_week, 3);
    assert_eq!(r.sessions_target, 4);
    assert!((r.volume_last_week_lb - 3000.0).abs() < 0.001);
    assert!((r.volume_prior_week_lb - 1600.0).abs() < 0.001);
    assert_eq!(r.volume_delta_pct(), Some(87));
}

#[test]
fn counts_prs_as_new_top_weight_over_all_prior_history() {
    // 40 -> 45 (before last week) -> 50 in last week (PR) -> 50 again (not a PR).
    let history = vec![("ua1", vec![bout(40, 40.0), bout(44, 45.0), bout(50, 50.0), bout(53, 50.0)])];
    let r = assemble(&snapshot(vec![], history), false);
    assert_eq!(r.prs_last_week, 1);
}

#[test]
fn a_swap_to_a_heavier_lift_is_not_a_pr() {
    // The slot held a 60 lb row, then last week the coach rotated it to a 120 lb pulldown. History
    // is filed by slot, but the pulldown's first bout is not beating the row's best.
    let history = vec![("ua1", vec![
        Bout { performed_exercise_id: Some("row".into()), ..bout(44, 60.0) },
        Bout { performed_exercise_id: Some("pulldown".into()), ..bout(51, 120.0) },
    ])];
    let r = assemble(&snapshot(vec![], history), false);
    assert_eq!(r.prs_last_week, 0);
}

#[test]
fn first_ever_bout_is_not_a_pr() {
    let r = assemble(&snapshot(vec![], vec![("ua1", vec![bout(51, 45.0)])]), false);
    assert_eq!(r.prs_last_week, 0);
}

#[test]
fn fatigue_band_falls_back_when_gates_unmet() {
    let r = assemble(&snapshot(vec![], vec![]), false);
    assert_eq!(r.fatigue_band, "No read yet");
    assert_eq!(r.fatigue_score, None);
}

#[test]
fn focus_line_follows_the_week_shape() {
    let calm = assemble(&snapshot(vec![], vec![]), false);
    assert!(calm.focus_line.contains("quiet week"), "{}", calm.focus_line);
    let deload = assemble(&snapshot(vec![], vec![]), true);
    assert!(deload.focus_line.contains("Recovery"), "{}", deload.focus_line);
}

#[test]
fn focus_line_tracks_the_mesocycle_phase() {
    // weekStart = day 56. With no deload, the block is anchored on the first session, so the
    // week-in-block (and thus the phase cue) is set by how far back that first session sits.
    let line = |first_day: i64| assemble(&snapshot(block_sessions(first_day, 8), vec![]), false).focus_line;
    let accumulation = line(49);
    assert!(accumulation.contains("accumulation"), "week 1 -> accumulation: {accumulation}");
    let mid = line(42);
    assert!(mid.contains("Mid-block"), "week 2 -> mid-block: {mid}");
    let peak = line(28);
    assert!(peak.contains("Peak week"), "week 4 -> peak: {peak}");
    let overdue = line(0);
    assert!(overdue.contains("lighter week"), "week 8 -> ease off soon: {overdue}");
}

#[test]
fn focus_line_below_the_data_gate_falls_to_a_data_grounded_quiet_line() {
    // Only 4 sessions: not enough block to name a phase, so a line grounded in the week's own
    // numbers holds (here: 4 of 4 sessions in -> the "every session" cue), never the old generic.
    let r = assemble(&snapshot(block_sessions(49, 4), vec![]), false);
    assert!(r.focus_line.contains("Every session"), "{}", r.focus_line);
}

#[test]
fn assemble_is_deterministic() {
    let s = snapshot(vec![session(50, 1000.0)], vec![]);
    assert_eq!(assemble(&s, false), assemble(&s, false));
}

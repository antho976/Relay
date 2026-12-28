//! Kotlin `domain/coach/BlockPlanner.kt`: the training block as a state machine advanced once a
//! week, keyed by ISO week id and compared in order, so a second pass in a week moves nothing and a
//! block never moves backwards. A week with no workout holds the block; empty weeks as long as a
//! layoff (two) start a block past Accumulate again from week 1; fatigue at the deload line pulls the
//! deload forward, never before week 3. `BlockPhase` itself is [`crate::progression::BlockPhase`].
//!
//! New in Avex RS (RS_SPEC 1.3): the block always runs. Kotlin's was started by the user; the store
//! starts one whenever none is active ([`start`] with Kotlin's defaults), so a block that served its
//! deload is followed by the next at the following pass.

use super::{days_between_dates, plus_days, week_start};
use crate::progression::{AdaptThresholds, BlockPhase, LAYOFF_MIN_DAYS};
use jiff::civil::Date;

/// How long a block runs, its lighter week last. Chosen, 2026-12-28: 8 (Kotlin 5). A planned week
/// off did nothing for growth and cost some strength in the one trial of it (Coleman 2024), and
/// real fatigue still brings one early ([`advance`]); a beginner's joints get this one.
pub const DEFAULT_WEEKS: i32 = 8;
/// Kotlin `MIN_WEEKS`.
pub const MIN_WEEKS: i32 = 3;
/// Kotlin `LAYOFF_WEEKS`: empty weeks in a row that make a layoff.
pub const LAYOFF_WEEKS: i32 = (LAYOFF_MIN_DAYS / 7) as i32;
/// The intent Kotlin writes for a block with no goal behind it (Avex RS has no hand-set goals).
pub const DEFAULT_INTENT: &str = "Build steadily, then take a planned week back.";

/// Kotlin `TrainingBlock` (without `focusGoalId`, which Avex RS dropped with hand-set goals).
#[derive(Debug, Clone, PartialEq)]
pub struct Block {
    pub id: i64,
    pub phase: BlockPhase,
    pub week_index: i32,
    pub planned_weeks: i32,
    pub intent: String,
    pub started_at: i64,
    pub last_advanced_week: String,
    pub ended_at: Option<i64>,
}

impl Block {
    pub fn is_active(&self) -> bool { self.ended_at.is_none() }
}

/// Kotlin `BlockPhase.code` / `fromCode`.
pub fn phase_code(p: BlockPhase) -> &'static str {
    match p { BlockPhase::Accumulate => "accumulate", BlockPhase::Intensify => "intensify", BlockPhase::Peak => "peak", BlockPhase::Deload => "deload" }
}
pub fn phase_from_code(code: &str) -> Option<BlockPhase> {
    [BlockPhase::Accumulate, BlockPhase::Intensify, BlockPhase::Peak, BlockPhase::Deload].into_iter().find(|p| phase_code(*p) == code)
}

/// Kotlin `BlockPlanner.start`.
pub fn start(now_ms: i64, week_id: &str, planned_weeks: i32, intent: &str) -> Block {
    Block {
        id: 0, phase: BlockPhase::Accumulate, week_index: 1, planned_weeks: planned_weeks.max(MIN_WEEKS), intent: intent.into(),
        started_at: now_ms, last_advanced_week: week_id.into(), ended_at: None,
    }
}

/// Kotlin `weeksBetween`: whole weeks from one id to the other, 0 when either does not read.
pub fn weeks_between(from: &str, to: &str) -> i64 {
    match (week_start(from), week_start(to)) {
        (Some(a), Some(b)) => days_between_dates(a, b) / 7,
        _ => 0,
    }
}

/// Kotlin `BlockPlanner.advance`. `trained_in_week(monday)`: a finished session in that ISO week.
pub fn advance(block: &Block, week_id: &str, now_ms: i64, fatigue_score: i32, t: &AdaptThresholds, trained_in_week: &dyn Fn(Date) -> bool) -> Block {
    if !block.is_active() { return block.clone(); }
    let elapsed = weeks_between(&block.last_advanced_week, week_id);
    if elapsed <= 0 { return block.clone(); }
    let first = week_start(&block.last_advanced_week);
    let mut out = block.clone();
    let mut stepped = 0;
    let mut held_run = 0;
    for k in 0..elapsed {
        if !out.is_active() || stepped > block.planned_weeks { return out; }
        let completed = first.map(|f| plus_days(f, 7 * k));
        let held = completed.is_some_and(|c| out.phase != BlockPhase::Deload && !trained_in_week(c));
        if held {
            held_run += 1;
            if held_run >= LAYOFF_WEEKS && out.phase != BlockPhase::Accumulate {
                out = Block { phase: BlockPhase::Accumulate, week_index: 1, ..out };
            }
            continue;
        }
        held_run = 0;
        out = step(&out, week_id, now_ms, fatigue_score, t);
        stepped += 1;
    }
    if out.is_active() { Block { last_advanced_week: week_id.into(), ..out } } else { out }
}

/// Kotlin `step`: one week of the state machine.
fn step(block: &Block, week_id: &str, now_ms: i64, fatigue_score: i32, t: &AdaptThresholds) -> Block {
    let next = block.week_index + 1;
    if block.phase == BlockPhase::Deload {
        return Block { ended_at: Some(now_ms), last_advanced_week: week_id.into(), ..block.clone() };
    }
    let early = fatigue_score >= t.deload_score_threshold && next >= MIN_WEEKS;
    let phase = if early || next >= block.planned_weeks { BlockPhase::Deload }
        else if next >= block.planned_weeks - 1 { BlockPhase::Peak }
        else if next >= block.planned_weeks - 2 { BlockPhase::Intensify }
        else { BlockPhase::Accumulate };
    Block { phase, week_index: next, last_advanced_week: week_id.into(), ..block.clone() }
}

/// Kotlin `weeksToDeload`.
pub fn weeks_to_deload(b: &Block) -> i32 { if b.phase == BlockPhase::Deload { 0 } else { (b.planned_weeks - b.week_index).max(0) } }

/// Kotlin `describe`: "Week 2 of 5, building volume. Deload in 3 weeks."
pub fn describe(b: &Block) -> String {
    if b.phase == BlockPhase::Deload { return format!("Deload week. {}", purpose(b)); }
    let p = purpose(b);
    let mut c = p.chars();
    let lower = c.next().map_or(String::new(), |f| f.to_lowercase().collect::<String>() + c.as_str());
    format!("Week {} of {}, {lower}", b.week_index, b.planned_weeks)
}

/// Kotlin `purpose`.
pub fn purpose(b: &Block) -> String {
    let w = weeks_to_deload(b);
    match b.phase {
        BlockPhase::Accumulate => format!("Building volume. {}", if w > 0 { format!("Deload in {w} weeks.") } else { String::new() }),
        BlockPhase::Intensify => "Trading volume for load.".into(),
        BlockPhase::Peak => "Expressing what you built.".into(),
        BlockPhase::Deload => "Loads and volume come down so the work catches up with you.".into(),
    }.trim().to_string()
}

/// Kotlin `isTestWeek`.
pub fn is_test_week(b: &Block) -> bool { b.phase == BlockPhase::Peak }

/// Kotlin `entersDeload`: the advance just carried the block into its live deload week.
pub fn enters_deload(before: &Block, after: &Block) -> bool {
    after.is_active() && after.phase == BlockPhase::Deload && before.phase != BlockPhase::Deload
}

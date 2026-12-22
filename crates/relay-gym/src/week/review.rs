//! Kotlin `domain/coach/WeeklyReview.kt`: the week's report figures (the Week Brief's "Last week").
//! Calendar weeks in the zone, so a DST week is still Monday to Monday.

use super::block::{self, Block};
use super::fatigue;
use super::{average, date_of, days_between_dates, plus_days, round_half_up, start_of_day_ms, Snapshot, DAY_MS};
use crate::progression::{AdaptThresholds, Bout};
use std::collections::BTreeSet;

/// Kotlin `WeeklyReviewData`.
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Review {
    pub sessions_last_week: usize,
    pub sessions_target: usize,
    pub volume_last_week_lb: f64,
    pub volume_prior_week_lb: f64,
    pub prs_last_week: usize,
    pub tracked_lifts: usize,
    pub stalled_lifts: usize,
    pub fatigue_score: Option<i32>,
    /// "Fresh", "Building", "Deload soon", "No read yet".
    pub fatigue_band: String,
    pub focus_line: String,
    pub resting_hr_bpm: Option<i64>,
    pub used_health_signals: bool,
    pub cardio_minutes_last_week: i32,
}

impl Review {
    /// Kotlin `volumeDeltaPct` (truncated toward zero).
    pub fn volume_delta_pct(&self) -> Option<i64> {
        (self.volume_prior_week_lb > 0.0).then(|| (((self.volume_last_week_lb - self.volume_prior_week_lb) / self.volume_prior_week_lb) * 100.0) as i64)
    }
}

/// Kotlin `WeeklyReview.assemble`. `week_start_ms` is this Monday's local midnight.
pub fn assemble(s: &Snapshot, week_start_ms: i64, sessions_target: usize, has_deload_shadow: bool, block: Option<&Block>, t: &AdaptThresholds) -> Review {
    let week_start = date_of(week_start_ms, &s.tz);
    let last_start = start_of_day_ms(plus_days(week_start, -7), &s.tz);
    let prior_start = start_of_day_ms(plus_days(week_start, -14), &s.tz);
    let last: Vec<_> = s.sessions.iter().filter(|x| x.started_at >= last_start && x.started_at < week_start_ms).collect();
    let prior: Vec<_> = s.sessions.iter().filter(|x| x.started_at >= prior_start && x.started_at < last_start).collect();

    let mut prs = 0;
    for (slot, bouts) in &s.history {
        let mut groups: Vec<(String, Vec<&Bout>)> = Vec::new();
        for b in bouts {
            let k = b.performed_exercise_id.clone().unwrap_or_else(|| slot.clone());
            match groups.iter_mut().find(|(g, _)| *g == k) { Some((_, v)) => v.push(b), None => groups.push((k, vec![b])) }
        }
        for (_, mut g) in groups {
            g.sort_by_key(|b| b.session_started_at);
            let mut best: Option<f64> = None;
            for b in g {
                if b.skipped { continue; }
                let Some(top) = b.sets.iter().filter(|x| x.is_working_strength_set()).filter_map(|x| x.weight_lb).reduce(f64::max) else { continue };
                if best.is_some_and(|p| top > p) && b.session_started_at >= last_start && b.session_started_at < week_start_ms { prs += 1; }
                if best.is_none_or(|p| top > p) { best = Some(top); }
            }
        }
    }

    let phase = block.filter(|b| b.is_active()).map(|b| b.phase);
    let stalled: BTreeSet<String> = s.ladder(t, phase).iter().map(rec_id).collect();
    let tracked = s.history.values().filter(|b| b.iter().filter(|b| !b.skipped && b.sets.iter().any(|x| x.is_working_strength_set())).count() > t.plateau_min_bouts).count();
    let f = fatigue::fatigue(s, t);
    let band = match &f {
        None => "No read yet",
        Some(f) if f.score >= t.deload_score_threshold => "Deload soon",
        Some(f) if f.score >= t.deload_score_threshold - t.consolidate_band_points => "Building",
        Some(_) => "Fresh",
    };
    let hr_start = s.now_ms - t.deload_window_days * DAY_MS;
    let recent_hr: Vec<f64> = s.health.resting_hr.iter().filter(|(at, _)| *at >= hr_start).map(|(_, b)| *b as f64).collect();
    let avg_hr = (!recent_hr.is_empty()).then(|| round_half_up(average(recent_hr)));
    let used_health = !s.health.resting_hr.is_empty() || !s.health.sleep_nights.is_empty();
    let cardio_min = s.cardio.iter().filter(|c| c.date >= last_start && c.date < week_start_ms && c.kind != "rest").map(|c| c.duration_min).sum();
    let last_vol: f64 = last.iter().map(|x| x.total_volume_lb.unwrap_or(0.0)).fold(0.0, |a, b| a + b);
    let prior_vol: f64 = prior.iter().map(|x| x.total_volume_lb.unwrap_or(0.0)).fold(0.0, |a, b| a + b);

    let focus = if has_deload_shadow {
        "Recovery is the work this week. Go lighter, sleep more, and let the numbers reset.".to_string()
    } else if !stalled.is_empty() {
        "Chase the top of your rep ranges on the stalled lifts. Finishing the range is what restarts progress.".to_string()
    } else {
        block.map(block::describe)
            .or_else(|| mesocycle_focus(s, week_start, t))
            .unwrap_or_else(|| quiet_focus(last.len(), sessions_target, prs, last_vol, prior_vol))
    };
    Review {
        sessions_last_week: last.len(), sessions_target, volume_last_week_lb: last_vol, volume_prior_week_lb: prior_vol,
        prs_last_week: prs, tracked_lifts: tracked, stalled_lifts: stalled.len(), fatigue_score: f.as_ref().map(|f| f.score),
        fatigue_band: band.into(), focus_line: focus, resting_hr_bpm: avg_hr, used_health_signals: used_health, cardio_minutes_last_week: cardio_min,
    }
}

/// Kotlin `Recommendation.id`'s exercise for the ladder's calls (`map { it.id }.distinct()`).
fn rec_id(r: &crate::progression::Recommendation) -> String {
    use crate::progression::Recommendation as R;
    match r {
        R::WeightChange(w) => format!("progression.weight:{}", w.exercise_id),
        R::RepRangeShift(x) => format!("progression.reps:{}", x.exercise_id),
        R::VariationSwap(x) => format!("progression.swap:{}", x.exercise_id),
    }
}

/// Kotlin `quietFocus`.
fn quiet_focus(sessions: usize, target: usize, prs: usize, last: f64, prior: f64) -> String {
    let delta = (prior > 0.0).then(|| (((last - prior) / prior) * 100.0) as i64);
    if prs > 0 { return format!("{prs} PR{} last week. Hold the approach and keep the ranges full.", if prs == 1 { "" } else { "s" }); }
    match delta {
        Some(d) if d >= 5 => return format!("Volume climbed {d}% on the week before. Same plan, keep filling your ranges."),
        Some(d) if d <= -5 => return format!("Volume dipped {}%. Get the sessions in and finish every range.", -d),
        _ => {}
    }
    if target > 0 && sessions >= target { return "Every session in last week. Fill the top of each range, then add load.".into(); }
    if target > 0 && sessions >= 1 && sessions < target { return format!("{} short of target last week. The plan works if you run it.", target - sessions); }
    "A quiet week. Fill each rep range, then add weight.".into()
}

/// Kotlin `mesocycleFocus`.
fn mesocycle_focus(s: &Snapshot, week_start: jiff::civil::Date, t: &AdaptThresholds) -> Option<String> {
    if s.sessions.len() < t.deload_min_sessions { return None; }
    let anchor = [
        s.sessions.iter().rev().find(|x| x.session_type == "deload" || x.deload_marked_here).map(|x| x.started_at),
        s.last_deload_applied_ms,
        s.sessions.first().map(|x| x.started_at),
    ].into_iter().flatten().max()?;
    let weeks_in = days_between_dates(date_of(anchor, &s.tz), week_start) / 7;
    let meso = t.mesocycle_weeks;
    Some(if weeks_in < 1 { return None; }
    else if weeks_in == 1 { "Early in a fresh block, this is accumulation. Build reps and volume, keep the weights submaximal." }
    else if weeks_in >= meso { "A long stretch with no down week. A lighter week soon will bank the gains." }
    else if weeks_in >= meso - 1 { "Peak week of the block. Go after rep PRs and your heaviest clean sets." }
    else { "Mid-block: the volume is banked, so intensify. Finish the top of each range, then add load." }.into())
}

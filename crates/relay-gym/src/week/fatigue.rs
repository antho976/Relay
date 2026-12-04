//! Kotlin `domain/adapt/DeloadAdvisor.kt`, ported as it is: the fatigue score over the last 14 days,
//! every check named with its live reading whether it fires or not. The Health Connect checks
//! (sleep, resting HR, HRV, steps) read [`super::HealthSnap`], empty until plan stage 9, and then
//! read "no data" and do not fire.

use super::{average, fmt1, round_half_up, Snapshot, DAY_MS};
use crate::progression::{best_working_e1rm, AdaptThresholds, Bout, Confidence, EffortRating, SET_TYPE_WARMUP};

const POINTS_EFFORT_INFLATION: i32 = 2;
const POINTS_REP_DROPOFF: i32 = 1;
const POINTS_E1RM_REGRESSION: i32 = 2;
const POINTS_SICK: i32 = 2;
const POINTS_SORE: i32 = 1;
const POINTS_OVERDUE: i32 = 1;
const POINTS_PLATEAUS: i32 = 1;
const POINTS_SLEEP_DEBT: i32 = 2;
const POINTS_RESTING_HR: i32 = 2;
const POINTS_MOOD: i32 = 1;
const POINTS_HRV: i32 = 2;
const POINTS_DAILY_STEPS: i32 = 1;

/// Kotlin `FatigueCheck`: one named check, its live reading, its points and whether it fired.
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct FatigueCheck {
    pub name: String,
    pub reading: String,
    pub points: i32,
    pub fired: bool,
    /// Still short of its own data gate: the reading is progress toward it.
    pub gated: bool,
    /// The driver sentence when fired.
    pub driver: Option<String>,
}

/// Kotlin `FatigueAssessment`.
#[derive(Debug, Clone, PartialEq)]
pub struct FatigueAssessment {
    pub score: i32,
    pub drivers: Vec<String>,
    pub checks: Vec<FatigueCheck>,
}

/// Kotlin `Recommendation.DeloadSuggestion`.
#[derive(Debug, Clone, PartialEq)]
pub struct DeloadSuggestion {
    pub score: i32,
    pub drivers: Vec<String>,
    pub reason: String,
    pub confidence: Confidence,
}

/// Kotlin `DeloadAdvisor.evaluate`.
pub fn evaluate(s: &Snapshot, t: &AdaptThresholds) -> Option<DeloadSuggestion> { suggestion_from(fatigue(s, t).as_ref(), t) }

/// Kotlin `suggestionFrom`: the deload call for an assessment already read.
pub fn suggestion_from(f: Option<&FatigueAssessment>, t: &AdaptThresholds) -> Option<DeloadSuggestion> {
    let f = f?;
    if f.score < t.deload_score_threshold { return None; }
    Some(DeloadSuggestion {
        score: f.score,
        drivers: f.drivers.clone(),
        reason: format!("Accumulated fatigue: {}", f.drivers.join(" · ")),
        confidence: if f.score >= t.deload_high_score { Confidence::High } else { Confidence::Medium },
    })
}

/// Kotlin `fatigue`: the score and named drivers, `None` under the data gates or right after a deload.
pub fn fatigue(s: &Snapshot, t: &AdaptThresholds) -> Option<FatigueAssessment> {
    if s.sessions.len() < t.deload_min_sessions { return None; }
    let window_start = s.now_ms - t.deload_window_days * DAY_MS;
    if s.sessions.first()?.started_at > window_start { return None; }
    if let Some(recent) = last_deload_at(s) {
        if recent >= s.now_ms - t.deload_recent_deload_suppress_days * DAY_MS { return None; }
    }
    let checks = checks(s, t);
    Some(FatigueAssessment {
        score: checks.iter().filter(|c| c.fired).map(|c| c.points).sum(),
        drivers: checks.iter().filter_map(|c| c.driver.clone()).collect(),
        checks,
    })
}

/// Kotlin `lastDeloadAt`: a deload session, or the applied marker.
pub fn last_deload_at(s: &Snapshot) -> Option<i64> {
    let tagged = s.sessions.iter().rev().find(|x| x.session_type == "deload" || x.deload_marked_here).map(|x| x.started_at);
    [tagged, s.last_deload_applied_ms].into_iter().flatten().max()
}

fn plural(n: usize) -> &'static str { if n == 1 { "" } else { "s" } }

/// Kotlin `checks` (`instrument`): every check with its reading, ungated.
pub fn checks(s: &Snapshot, t: &AdaptThresholds) -> Vec<FatigueCheck> {
    let sessions = &s.sessions;
    let window_start = s.now_ms - t.deload_window_days * DAY_MS;
    let prior_start = window_start - t.deload_prior_baseline_days * DAY_MS;
    let last_deload = last_deload_at(s);
    let since_ref = last_deload.or(sessions.first().map(|x| x.started_at)).unwrap_or(s.now_ms);
    let mut out = Vec::new();
    let window_bouts: Vec<&Bout> = s.history.values().flatten()
        .filter(|b| b.counts_for_progression() && b.session_started_at >= window_start && !b.skipped).collect();

    // Effort inflation.
    let rated: Vec<EffortRating> = window_bouts.iter().filter_map(|b| b.effort).collect();
    let hard_share = if rated.is_empty() { 0.0 } else {
        rated.iter().filter(|e| matches!(e, EffortRating::Hard | EffortRating::Brutal)).count() as f64 / rated.len() as f64
    };
    let window_volume: f64 = sessions.iter().filter(|x| x.started_at >= window_start).map(|x| x.total_volume_lb.unwrap_or(0.0)).fold(0.0, |a, b| a + b);
    let prior_volume: f64 = sessions.iter()
        .filter(|x| x.started_at >= window_start - t.deload_window_days * DAY_MS && x.started_at < window_start)
        .map(|x| x.total_volume_lb.unwrap_or(0.0)).fold(0.0, |a, b| a + b);
    let effort_gated = rated.len() < t.deload_min_rated_bouts;
    let effort_fired = !effort_gated && hard_share >= t.deload_effort_share && prior_volume > 0.0 && window_volume <= prior_volume;
    let pct = round_half_up(hard_share * 100.0);
    out.push(FatigueCheck {
        name: "Effort inflation".into(),
        reading: if effort_gated { format!("{} of {} rated sets", rated.len(), t.deload_min_rated_bouts) } else { format!("{pct}% hard") },
        points: POINTS_EFFORT_INFLATION, fired: effort_fired, gated: effort_gated,
        driver: effort_fired.then(|| format!("{pct}% of recent sets rated hard/brutal at flat volume")),
    });

    // Rep drop-off within a bout.
    let dropoffs: Vec<f64> = window_bouts.iter().filter_map(|b| {
        let sets: Vec<_> = b.sets.iter().filter(|x| x.lift().is_rep_set() && x.set_type.as_deref() != Some(SET_TYPE_WARMUP)).collect();
        if sets.len() < 3 { return None; }
        let first = sets[0].reps;
        if first <= 0 { return None; }
        Some((first - sets[sets.len() - 1].reps) as f64 / first as f64)
    }).collect();
    let drop_avg = if dropoffs.is_empty() { 0.0 } else { average(dropoffs.iter().copied()) };
    let drop_gated = dropoffs.len() < t.deload_min_dropoff_bouts;
    let drop_fired = !drop_gated && drop_avg >= t.deload_dropoff_threshold;
    let dpct = round_half_up(drop_avg * 100.0);
    out.push(FatigueCheck {
        name: "Rep drop-off".into(),
        reading: if drop_gated { format!("{} of {} bouts", dropoffs.len(), t.deload_min_dropoff_bouts) } else { format!("~{dpct}% fade") },
        points: POINTS_REP_DROPOFF, fired: drop_fired, gated: drop_gated,
        driver: drop_fired.then(|| format!("reps dropping ~{dpct}% within sessions")),
    });

    // e1RM regression, within the lift performed.
    let best = |bs: &[&Bout]| best_working_e1rm(&bs.iter().flat_map(|b| b.sets.iter().cloned()).collect::<Vec<_>>());
    let mut regressing = 0usize;
    for (slot_id, bouts) in &s.history {
        let mut groups: Vec<(String, Vec<&Bout>)> = Vec::new();
        for b in bouts.iter().filter(|b| b.counts_for_progression() && !b.skipped) {
            let key = b.performed_exercise_id.clone().unwrap_or_else(|| slot_id.clone());
            match groups.iter_mut().find(|(k, _)| *k == key) {
                Some((_, v)) => v.push(b),
                None => groups.push((key, vec![b])),
            }
        }
        for (_, lift) in groups {
            let win: Vec<&Bout> = lift.iter().copied().filter(|b| b.session_started_at >= window_start).collect();
            let pri: Vec<&Bout> = lift.iter().copied().filter(|b| b.session_started_at >= prior_start && b.session_started_at < window_start).collect();
            let (Some(wb), Some(pb)) = (best(&win), best(&pri)) else { continue };
            if wb < pb * t.deload_regression_fraction { regressing += 1; }
        }
    }
    let regression_fired = regressing >= t.deload_regression_lifts;
    out.push(FatigueCheck {
        name: "Strength regression".into(),
        reading: format!("{regressing} lift{} down", plural(regressing)),
        points: POINTS_E1RM_REGRESSION, fired: regression_fired, gated: false,
        driver: regression_fired.then(|| format!("{regressing} lifts below last month's strength")),
    });

    // Rest-day flags.
    let window_cardio: Vec<_> = s.cardio.iter().filter(|c| c.date >= window_start).collect();
    let sick = window_cardio.iter().any(|c| c.rest_reason.as_deref() == Some("sick"));
    let sore = window_cardio.iter().any(|c| c.rest_reason.as_deref() == Some("sore"));
    out.push(FatigueCheck {
        name: "Rest-day flags".into(),
        reading: (if sick { "sick day logged" } else if sore { "soreness flagged" } else { "none flagged" }).into(),
        points: if sore && !sick { POINTS_SORE } else { POINTS_SICK }, fired: sick || sore, gated: false,
        driver: if sick { Some("sick day logged recently".into()) } else if sore { Some("soreness flagged on a rest day".into()) } else { None },
    });

    // Sleep debt (Health Connect).
    let sleep: Vec<i32> = s.health.sleep_nights.iter().filter(|(end, _)| *end >= window_start).map(|(_, m)| *m).collect();
    let sleep_avg = if sleep.is_empty() { 0.0 } else { average(sleep.iter().map(|m| *m as f64)) };
    let sleep_gated = !sleep.is_empty() && sleep.len() < t.deload_min_sleep_nights;
    let sleep_fired = sleep.len() >= t.deload_min_sleep_nights && sleep_avg <= t.deload_sleep_debt_minutes as f64;
    out.push(FatigueCheck {
        name: "Sleep debt".into(),
        reading: if sleep.is_empty() { "no data".into() } else if sleep_gated { format!("{} of {} nights", sleep.len(), t.deload_min_sleep_nights) }
            else { format!("{}h avg", fmt1(sleep_avg / 60.0)) },
        points: POINTS_SLEEP_DEBT, fired: sleep_fired, gated: sleep_gated,
        driver: sleep_fired.then(|| format!("averaging {}h sleep over {} nights", fmt1(sleep_avg / 60.0), sleep.len())),
    });

    // Resting HR against the prior month (Health Connect).
    let win_hr: Vec<f64> = s.health.resting_hr.iter().filter(|(at, _)| *at >= window_start).map(|(_, b)| *b as f64).collect();
    let pri_hr: Vec<f64> = s.health.resting_hr.iter().filter(|(at, _)| *at >= prior_start && *at < window_start).map(|(_, b)| *b as f64).collect();
    let hr_ready = win_hr.len() >= t.deload_min_resting_hr_samples && pri_hr.len() >= t.deload_min_resting_hr_samples;
    let hr_delta = if hr_ready { average(win_hr.iter().copied()) - average(pri_hr.iter().copied()) } else { 0.0 };
    let hr_fired = hr_ready && average(pri_hr.iter().copied()) > 0.0 && hr_delta >= t.deload_resting_hr_delta_bpm as f64;
    let hr_building = !win_hr.is_empty() && !hr_ready;
    out.push(FatigueCheck {
        name: "Resting heart rate".into(),
        reading: if win_hr.is_empty() { "no data".into() } else if hr_building { format!("{} of {} readings", win_hr.len(), t.deload_min_resting_hr_samples) }
            else { format!("{}{} bpm", if hr_delta >= 0.0 { "+" } else { "" }, round_half_up(hr_delta)) },
        points: POINTS_RESTING_HR, fired: hr_fired, gated: hr_building,
        driver: hr_fired.then(|| format!("resting HR up {} bpm vs your baseline", round_half_up(hr_delta))),
    });

    // Session mood.
    let moods: Vec<_> = s.moods.iter().filter(|m| m.recorded_at >= window_start).collect();
    let low = moods.iter().filter(|m| m.mood == "drained" || m.mood == "off").count();
    let mood_share = if moods.is_empty() { 0.0 } else { low as f64 / moods.len() as f64 };
    let mood_gated = !moods.is_empty() && moods.len() < t.deload_min_moods;
    let mood_fired = moods.len() >= t.deload_min_moods && mood_share >= t.deload_low_mood_share;
    out.push(FatigueCheck {
        name: "Session mood".into(),
        reading: if moods.is_empty() { "no data".into() } else if mood_gated { format!("{} of {} ratings", moods.len(), t.deload_min_moods) }
            else { format!("{low} of {} rough", moods.len()) },
        points: POINTS_MOOD, fired: mood_fired, gated: mood_gated,
        driver: mood_fired.then(|| format!("{low} of your last {} sessions felt drained or off", moods.len())),
    });

    // HRV against the prior month (Health Connect).
    let win_hrv: Vec<f64> = s.health.hrv.iter().filter(|(at, _)| *at >= window_start).map(|(_, v)| *v).collect();
    let pri_hrv: Vec<f64> = s.health.hrv.iter().filter(|(at, _)| *at >= prior_start && *at < window_start).map(|(_, v)| *v).collect();
    let hrv_gated = !win_hrv.is_empty() && (win_hrv.len() < t.deload_min_hrv_samples || pri_hrv.len() < t.deload_min_hrv_samples);
    let hrv_ready = win_hrv.len() >= t.deload_min_hrv_samples && pri_hrv.len() >= t.deload_min_hrv_samples;
    let pri_avg = if hrv_ready { average(pri_hrv.iter().copied()) } else { 0.0 };
    let win_avg = if hrv_ready { average(win_hrv.iter().copied()) } else { 0.0 };
    let drop = if hrv_ready && pri_avg > 0.0 { (pri_avg - win_avg) / pri_avg } else { 0.0 };
    let hrv_fired = hrv_ready && pri_avg > 0.0 && drop >= t.deload_hrv_drop_fraction;
    out.push(FatigueCheck {
        name: "Heart-rate variability".into(),
        reading: if win_hrv.is_empty() { "no data".into() } else if hrv_gated { format!("{} of {} readings", win_hrv.len(), t.deload_min_hrv_samples) }
            else { format!("{}{}%", if drop > 0.0 { "−" } else { "+" }, round_half_up(drop.abs() * 100.0)) },
        points: POINTS_HRV, fired: hrv_fired, gated: hrv_gated,
        driver: hrv_fired.then(|| format!("HRV down {}% against your own baseline", round_half_up(drop * 100.0))),
    });

    // Daily steps (Health Connect).
    let steps: Vec<f64> = s.health.daily_steps.iter().filter(|(d, _)| *d >= window_start).map(|(_, n)| *n as f64).collect();
    let steps_avg = if steps.is_empty() { 0.0 } else { average(steps.iter().copied()) };
    let steps_gated = !steps.is_empty() && steps.len() < t.deload_min_step_days;
    let steps_fired = steps.len() >= t.deload_min_step_days && steps_avg >= t.deload_high_daily_steps as f64;
    out.push(FatigueCheck {
        name: "Daily movement".into(),
        reading: if steps.is_empty() { "no data".into() } else if steps_gated { format!("{} of {} days", steps.len(), t.deload_min_step_days) }
            else { format!("{} steps/day", round_half_up(steps_avg)) },
        points: POINTS_DAILY_STEPS, fired: steps_fired, gated: steps_gated,
        driver: steps_fired.then(|| format!("averaging {} steps a day on top of training", round_half_up(steps_avg))),
    });

    // Overdue.
    let overdue_fired = since_ref <= s.now_ms - t.deload_no_deload_weeks * 7 * DAY_MS;
    let since_weeks = (s.now_ms - since_ref) / (7 * DAY_MS);
    out.push(FatigueCheck {
        name: "Time since deload".into(),
        reading: if last_deload.is_none() { "none logged".into() } else { format!("{since_weeks} wk{} ago", if since_weeks == 1 { "" } else { "s" }) },
        points: POINTS_OVERDUE, fired: overdue_fired, gated: false,
        driver: overdue_fired.then(|| format!("no deload week in {}+ weeks", t.deload_no_deload_weeks)),
    });

    // Plateaus.
    let plateaus = s.ladder(t, None).len();
    let plateau_fired = plateaus >= t.deload_plateau_count;
    out.push(FatigueCheck {
        name: "Plateaued lifts".into(),
        reading: format!("{plateaus} lift{}", plural(plateaus)),
        points: POINTS_PLATEAUS, fired: plateau_fired, gated: false,
        driver: plateau_fired.then(|| format!("{plateaus} lifts plateaued")),
    });
    out
}

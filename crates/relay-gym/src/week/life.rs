//! Kotlin `domain/coach/LifeEvents.kt` (the life state: sick, sore, injured, a layoff; whether a
//! change's watch window can be judged; the coach's line for it) and `WeightPhase.kt` (the cut read
//! from weigh-ins). The layoff ramp and a stale lift's ease are in [`crate::progression`] already;
//! this is the same layoff read on the zone's calendar.

use super::{calendar_days, CardioSnap, CheckinSnap, InjurySnap, SessionSnap, WeighIn, DAY_MS, HOUR_MS};
use crate::library::MuscleGroup;
use crate::progression::{gap_phrase, Layoff, LAYOFF_MIN_DAYS, RAMP_DAYS, RAMP_SCALE};
use jiff::tz::TimeZone;
use std::collections::BTreeSet;

/// Kotlin `SICK_WINDOW_DAYS`: a sick flag speaks for this long.
pub const SICK_WINDOW_DAYS: i64 = 3;
/// Kotlin `SORENESS_WINDOW_HOURS`.
pub const SORENESS_WINDOW_HOURS: i64 = 36;

/// Kotlin `LifeEvents.State`.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct LifeState {
    pub sick: bool,
    pub layoff: Option<Layoff>,
    pub sore_muscles: BTreeSet<MuscleGroup>,
    pub restricted_muscles: BTreeSet<MuscleGroup>,
    pub restricted_exercise_ids: BTreeSet<String>,
    /// Every illness signal's instant, sorted.
    pub sick_at_ms: Vec<i64>,
}

impl LifeState {
    /// Kotlin `easeOff`.
    pub fn ease_off(&self) -> bool { self.sick || self.layoff.as_ref().is_some_and(|l| l.returning || l.away) }
    /// Kotlin `loadScale`.
    pub fn load_scale(&self) -> f64 { if self.layoff.as_ref().is_some_and(|l| l.away || l.returning) { RAMP_SCALE } else { 1.0 } }
    /// Kotlin `rampNote`.
    pub fn ramp_note(&self) -> Option<String> { self.layoff.as_ref().and_then(Layoff::ramp_note) }
}

/// Kotlin `LifeEvents.assess`.
pub fn assess(sessions: &[SessionSnap], checkins: &[CheckinSnap], cardio: &[CardioSnap], restrictions: &[InjurySnap],
              now_ms: i64, tz: &TimeZone) -> LifeState {
    let sick_checkin = checkins.iter().any(|c| c.sick && now_ms - c.recorded_at <= SICK_WINDOW_DAYS * DAY_MS);
    let sick_cardio = cardio.iter().any(|c| c.rest_reason.as_deref() == Some("sick") && now_ms - c.date <= SICK_WINDOW_DAYS * DAY_MS);
    let mut sick_at: Vec<i64> = checkins.iter().filter(|c| c.sick).map(|c| c.recorded_at)
        .chain(cardio.iter().filter(|c| c.rest_reason.as_deref() == Some("sick")).map(|c| c.date)).collect();
    sick_at.sort_unstable();
    let sore = checkins.iter().filter(|c| now_ms - c.recorded_at <= SORENESS_WINDOW_HOURS * HOUR_MS)
        .flat_map(|c| c.sore_muscles.split(',').filter_map(|m| MuscleGroup::from_code(m.trim())).collect::<Vec<_>>()).collect();
    let active: Vec<&InjurySnap> = restrictions.iter().filter(|r| r.cleared_at.is_none()).collect();
    LifeState {
        sick: sick_checkin || sick_cardio,
        layoff: layoff(sessions, now_ms, tz),
        sore_muscles: sore,
        restricted_muscles: active.iter().filter(|r| r.scope == "muscle").filter_map(|r| MuscleGroup::from_code(&r.target_key)).collect(),
        restricted_exercise_ids: active.iter().filter(|r| r.scope == "exercise").map(|r| r.target_key.clone()).collect(),
        sick_at_ms: sick_at,
    }
}

/// Kotlin `LifeEvents.layoff` on the zone's calendar.
pub fn layoff(sessions: &[SessionSnap], now_ms: i64, tz: &TimeZone) -> Option<Layoff> {
    let mut f: Vec<i64> = sessions.iter().filter(|s| s.finished_at.is_some() && !s.is_untracked).map(|s| s.started_at).collect();
    f.sort_unstable();
    let last = *f.last()?;
    let since = calendar_days(last, now_ms, tz);
    if since >= LAYOFF_MIN_DAYS {
        return Some(Layoff { days: since, away: true, returning: false, returned_at_ms: None, gap_start_ms: last });
    }
    for i in (1..f.len()).rev() {
        let gap = calendar_days(f[i - 1], f[i], tz);
        if gap >= LAYOFF_MIN_DAYS {
            return Some(Layoff { days: gap, away: false, returning: now_ms - f[i] <= RAMP_DAYS * DAY_MS, returned_at_ms: Some(f[i]), gap_start_ms: f[i - 1] });
        }
        if now_ms - f[i] > (RAMP_DAYS + LAYOFF_MIN_DAYS) * DAY_MS { break; }
    }
    None
}

/// Kotlin `suppressesVerdict`: illness inside the window, or the window overlapping a layoff.
pub fn suppresses_verdict(applied_at_ms: i64, window_end_ms: i64, state: &LifeState) -> bool {
    if state.sick_at_ms.iter().any(|at| *at <= window_end_ms && at + SICK_WINDOW_DAYS * DAY_MS >= applied_at_ms) { return true; }
    let Some(l) = &state.layoff else { return false };
    let gap_end = l.returned_at_ms.unwrap_or(i64::MAX);
    applied_at_ms <= gap_end && window_end_ms >= l.gap_start_ms
}

/// Kotlin `LifeEvents.explain`.
pub fn explain(state: &LifeState) -> Option<String> {
    if state.sick { return Some("You flagged being unwell, so nothing is being pushed until that passes.".into()); }
    match &state.layoff {
        Some(l) if l.away => return Some(format!("It's been {}. When you're back, the first week eases in.", gap_phrase(l.days))),
        Some(l) if l.returning => return Some(format!("First week back after {} off, so loads hold about 10% under.", gap_phrase(l.days))),
        _ => {}
    }
    if !state.restricted_muscles.is_empty() || !state.restricted_exercise_ids.is_empty() {
        return Some("Working around what you flagged as injured until you clear it.".into());
    }
    None
}

// ── WeightPhase ──────────────────────────────────────────────────────────────

/// Kotlin `WeightPhase`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum WeightPhase { Cut, Maintain, Bulk, Unknown }

impl WeightPhase {
    /// Kotlin `MIN_ENTRIES`, `MIN_SPAN_DAYS`, `RATE_LB_PER_WEEK`.
    pub const MIN_ENTRIES: usize = 6;
    pub const MIN_SPAN_DAYS: i64 = 14;
    pub const RATE_LB_PER_WEEK: f64 = 0.5;

    pub fn code(self) -> &'static str {
        match self { Self::Cut => "cut", Self::Maintain => "maintain", Self::Bulk => "bulk", Self::Unknown => "unknown" }
    }

    /// Kotlin `WeightPhase.of`.
    pub fn of(entries: &[WeighIn]) -> WeightPhase {
        let mut s = entries.to_vec();
        s.sort_by_key(|e| e.recorded_at);
        if s.len() < Self::MIN_ENTRIES { return Self::Unknown; }
        if s[s.len() - 1].recorded_at - s[0].recorded_at < Self::MIN_SPAN_DAYS * DAY_MS { return Self::Unknown; }
        match rate_per_week(&s) {
            None => Self::Unknown,
            Some(r) if r <= -Self::RATE_LB_PER_WEEK => Self::Cut,
            Some(r) if r >= Self::RATE_LB_PER_WEEK => Self::Bulk,
            Some(_) => Self::Maintain,
        }
    }
}

/// Kotlin `WeightPhase.ratePerWeek`: least-squares pounds a week.
pub fn rate_per_week(entries: &[WeighIn]) -> Option<f64> {
    let mut s = entries.to_vec();
    s.sort_by_key(|e| e.recorded_at);
    if s.len() < 3 { return None; }
    let origin = s[0].recorded_at;
    let xs: Vec<f64> = s.iter().map(|e| (e.recorded_at - origin) as f64 / (7 * DAY_MS) as f64).collect();
    let ys: Vec<f64> = s.iter().map(|e| e.weight_lb).collect();
    let mx = super::average(xs.iter().copied());
    let my = super::average(ys.iter().copied());
    let (mut num, mut den) = (0.0, 0.0);
    for i in 0..xs.len() {
        num += (xs[i] - mx) * (ys[i] - my);
        den += (xs[i] - mx) * (xs[i] - mx);
    }
    if den == 0.0 { None } else { Some(num / den) }
}

/// Kotlin `WeightPhase.smoothedLatest`: the average of the last seven weigh-ins.
pub fn smoothed_latest(entries: &[WeighIn]) -> Option<f64> {
    if entries.is_empty() { return None; }
    let mut s = entries.to_vec();
    s.sort_by_key(|e| std::cmp::Reverse(e.recorded_at));
    Some(super::average(s.iter().take(7).map(|e| e.weight_lb)))
}

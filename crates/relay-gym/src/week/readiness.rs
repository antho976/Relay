//! Kotlin `domain/adapt/ReadinessAdvisor.kt` (System 6): today's readiness as a small bounded
//! percent with every part named, from life events, spacing, yesterday's load, the morning check-in,
//! the last session's mood, recent cardio and (from plan stage 9) Health Connect. Also Kotlin's
//! `ConditioningLoad.interferencePenalty`, the one thing cardio says to readiness.
//!
//! What it does to a day: [`crate::coach::plan_lift`] reads the scale (Avex RS eases reps, not
//! load), and [`super::directive`] turns a low one into a rest day.

use super::life::LifeState;
use super::{average, date_of, plus_days, CardioSnap, CheckinSnap, HealthSnap, MoodSnap, SessionSnap, DAY_MS, HOUR_MS};
use crate::library::MuscleGroup;
use crate::progression::{AdaptThresholds, Confidence, ReadinessScale};
use jiff::civil::Date;
use jiff::tz::TimeZone;
use std::collections::BTreeSet;

/// Kotlin `LESSON_READINESS`.
pub const LESSON_READINESS: &str = "coach.readiness_built_from";

/// Kotlin `ReadinessAdvisor.Readiness`.
#[derive(Debug, Clone, PartialEq)]
pub struct Readiness {
    pub scale: Option<ReadinessScale>,
    pub sore_muscles: BTreeSet<MuscleGroup>,
    pub life: LifeState,
}

/// Everything [`assess`] reads besides the life state.
#[derive(Debug, Clone, Default)]
pub struct ReadinessInputs<'a> {
    pub sessions: &'a [SessionSnap],
    pub cardio: &'a [CardioSnap],
    pub moods: &'a [MoodSnap],
    pub checkins: &'a [CheckinSnap],
    pub health: Option<&'a HealthSnap>,
}

/// Kotlin `ReadinessAdvisor.assess`.
pub fn assess(i: &ReadinessInputs, now_ms: i64, tz: &TimeZone, on_vacation: &dyn Fn(Date) -> bool, life: &LifeState, t: &AdaptThresholds) -> Readiness {
    let mut finished: Vec<&SessionSnap> = i.sessions.iter().filter(|s| s.finished_at.is_some() && !s.is_untracked).collect();
    finished.sort_by_key(|s| s.started_at);
    let done = |scale| Readiness { scale, sore_muscles: life.sore_muscles.clone(), life: life.clone() };
    if finished.len() < t.readiness_min_sessions { return done(None); }
    let mut pct = 0;
    let mut parts: Vec<String> = Vec::new();
    if life.sick { pct -= t.readiness_sick_penalty; parts.push("you flagged being unwell".into()); }
    if let Some(note) = life.ramp_note() { pct -= t.readiness_comeback_penalty; parts.push(note); }

    let last = finished.iter().max_by_key(|s| s.started_at).map(|s| s.started_at).unwrap_or(now_ms);
    let last_date = date_of(last, tz);
    let today = date_of(now_ms, tz);
    let mut days_since = 0;
    let mut d = plus_days(last_date, 1);
    while d <= today {
        if !on_vacation(d) { days_since += 1; }
        d = plus_days(d, 1);
    }
    let layoff_speaks = life.layoff.as_ref().is_some_and(|l| l.away || l.returning);
    if !layoff_speaks {
        if days_since >= 5 {
            pct -= 3;
            parts.push(format!("first session back after {days_since} days, ease in"));
        } else if (2..=4).contains(&days_since) {
            let rest = days_since - 1;
            pct += 1;
            parts.push(format!("fresh after {rest} rest day{}", if rest == 1 { "" } else { "s" }));
        }
    }

    let yesterday = plus_days(today, -1);
    if let Some(y) = finished.iter().rev().find(|s| date_of(s.started_at, tz) == yesterday) {
        // Against its own kind of day (new in Avex RS: Kotlin compared every day with every
        // other, so on an upper/lower split the upper day, which moves more pounds, read as
        // "heavy" every week and eased the leg day after it). Without day keys, Kotlin's read.
        let kind: Vec<&&SessionSnap> = finished.iter().filter(|s| s.day_key == y.day_key).collect();
        let vols: Vec<f64> = kind[kind.len().saturating_sub(8)..].iter().filter_map(|s| s.total_volume_lb).filter(|v| *v > 0.0).collect();
        if let Some(m) = median(vols) {
            if y.total_volume_lb.unwrap_or(0.0) > m * 1.25 { pct -= 2; parts.push("heavy session yesterday".into()); }
        }
    }

    let checkin = i.checkins.iter().filter(|c| c.has_answers() && now_ms - c.recorded_at <= t.readiness_checkin_hours * HOUR_MS)
        .fold(None::<&CheckinSnap>, |b, c| if b.is_none_or(|b| c.recorded_at > b.recorded_at) { Some(c) } else { b });
    if let Some(c) = checkin {
        if let Some(q) = c.sleep_quality {
            if q <= 2 { pct -= 2; parts.push("slept badly".into()); } else if q >= 5 { pct += 1; parts.push("slept well".into()); }
        }
        if c.soreness.is_some_and(|x| x >= 4) { pct -= 2; parts.push("sore".into()); }
        if c.stress.is_some_and(|x| x >= 4) { pct -= 1; parts.push("stressed".into()); }
        if let Some(m) = c.motivation {
            if m <= 2 { pct -= 1; parts.push("low drive".into()); } else if m >= 5 { pct += 1; parts.push("ready to go".into()); }
        }
    }
    let empty = HealthSnap::default();
    let h = i.health.unwrap_or(&empty);
    if checkin.and_then(|c| c.sleep_quality).is_none() {
        let night = h.sleep_nights.iter().filter(|(end, _)| *end <= now_ms && now_ms - end <= 20 * HOUR_MS)
            .fold(None::<&(i64, i32)>, |b, n| if b.is_none_or(|b| n.0 > b.0) { Some(n) } else { b });
        if let Some((_, min)) = night {
            if *min <= t.readiness_short_sleep_minutes { pct -= 2; parts.push(format!("short night ({}h)", min / 60)); }
            else if *min >= t.readiness_good_sleep_minutes { pct += 1; parts.push(format!("long night ({}h)", min / 60)); }
        }
    }
    let recent_hr: Vec<f64> = h.resting_hr.iter().filter(|(at, _)| *at >= now_ms - 2 * DAY_MS).map(|(_, b)| *b as f64).collect();
    let base_hr: Vec<f64> = h.resting_hr.iter().filter(|(at, _)| *at >= now_ms - 16 * DAY_MS && *at < now_ms - 2 * DAY_MS).map(|(_, b)| *b as f64).collect();
    if !recent_hr.is_empty() && base_hr.len() >= t.readiness_min_resting_hr_samples {
        let base = average(base_hr);
        if base > 0.0 {
            let delta = (average(recent_hr) - base) as i64;
            if delta >= t.readiness_resting_hr_delta_bpm as i64 { pct -= 2; parts.push(format!("resting HR up {delta} bpm")); }
        }
    }
    let recent_hrv: Vec<f64> = h.hrv.iter().filter(|(at, _)| *at >= now_ms - 2 * DAY_MS).map(|(_, v)| *v).collect();
    let base_hrv: Vec<f64> = h.hrv.iter().filter(|(at, _)| *at >= now_ms - 16 * DAY_MS && *at < now_ms - 2 * DAY_MS).map(|(_, v)| *v).collect();
    if !recent_hrv.is_empty() && base_hrv.len() >= t.readiness_min_hrv_samples {
        let normal = average(base_hrv);
        if normal > 0.0 {
            let drop = (((normal - average(recent_hrv)) / normal) * 100.0) as i64;
            if drop >= t.readiness_hrv_drop_percent as i64 { pct -= 1; parts.push(format!("HRV down {drop}%")); }
        }
    }
    let mood = i.moods.iter().filter(|m| m.recorded_at >= now_ms - t.readiness_mood_hours * HOUR_MS)
        .fold(None::<&MoodSnap>, |b, m| if b.is_none_or(|b| m.recorded_at > b.recorded_at) { Some(m) } else { b });
    match mood.map(|m| m.mood.as_str()) {
        Some(m @ ("drained" | "off")) => {
            pct -= t.readiness_low_mood_penalty;
            parts.push(format!("last session felt {}", if m == "drained" { "drained" } else { "off" }));
        }
        Some("strong") => { pct += t.readiness_strong_mood_bonus; parts.push("last session felt strong".into()); }
        _ => {}
    }
    let interference = interference_penalty(i.cardio, now_ms, tz);
    if interference > 0 { pct -= interference; parts.push("recent cardio load".into()); }
    let steps = h.daily_steps.iter().filter(|(d, _)| date_of(*d, tz) == yesterday)
        .fold(None::<&(i64, i32)>, |b, n| if b.is_none_or(|b| n.0 > b.0) { Some(n) } else { b });
    if steps.is_some_and(|(_, n)| *n >= t.readiness_high_step_day) { pct -= 1; parts.push("long day on your feet".into()); }

    let clamped = pct.clamp(-t.readiness_max_percent, t.readiness_max_percent);
    done((clamped != 0).then(|| ReadinessScale { percent: clamped, reason: parts.join(" · "), confidence: Confidence::Medium }))
}

fn median(mut v: Vec<f64>) -> Option<f64> {
    if v.is_empty() { return None; }
    v.sort_by(f64::total_cmp);
    let mid = v.len() / 2;
    Some(if v.len() % 2 == 1 { v[mid] } else { (v[mid - 1] + v[mid]) / 2.0 })
}

/// Kotlin `ConditioningLoad.zoneWeight`.
fn zone_weight(zone: i32) -> f64 { match zone { 1 => 1.0, 2 => 1.3, 3 => 1.8, 4 => 2.4, 5 => 3.0, _ => 1.3 } }

/// Kotlin `ConditioningLoad.of`: minutes times the zone's weight; a rest entry is nothing.
pub fn cardio_load(c: &CardioSnap) -> f64 {
    if c.rest_reason.is_some() { return 0.0; }
    let minutes = c.duration_min.max(0);
    if minutes == 0 { return 0.0; }
    let zone = c.hr_zone.as_deref().and_then(|z| z.parse::<i32>().ok()).filter(|z| (1..=5).contains(z))
        .or(match c.effort.as_deref() { Some("easy") => Some(2), Some("moderate") => Some(3), Some("hard") => Some(4), _ => None })
        .unwrap_or(2);
    minutes as f64 * zone_weight(zone)
}

/// Kotlin `MODERATE_DAY_LOAD`, `HARD_DAY_LOAD`.
pub const MODERATE_DAY_LOAD: f64 = 60.0;
pub const HARD_DAY_LOAD: f64 = 110.0;

/// Kotlin `ConditioningLoad.interferencePenalty`: the heavier of yesterday's and today's cardio.
pub fn interference_penalty(entries: &[CardioSnap], now_ms: i64, tz: &TimeZone) -> i32 {
    let today = date_of(now_ms, tz);
    let day_load = |d: Date| -> f64 { entries.iter().filter(|e| e.date <= now_ms && date_of(e.date, tz) == d).map(cardio_load).fold(0.0, |a, b| a + b) };
    let load = day_load(plus_days(today, -1)).max(day_load(today));
    if load >= HARD_DAY_LOAD { 2 } else if load >= MODERATE_DAY_LOAD { 1 } else { 0 }
}

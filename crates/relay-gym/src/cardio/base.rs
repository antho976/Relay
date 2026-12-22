//! Is the aerobic base improving? Kotlin `domain/engine/AerobicBase`, written and tested there and
//! called by nothing; Avex RS shows it on Cardio's Progress and in Monday's report (RS_SPEC 4).
//! Pace at the same effort (like with like, weather-free sessions only) and, once Health Connect
//! arrives (plan stage 9), the resting heart rate.

use super::CardioEntry;
use crate::week::DAY_MS;

pub const MIN_PACED_SESSIONS: usize = 4;
pub const PACE_MOVE_PCT: f64 = 3.0;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Trend { Improving, Holding, Detraining, Unknown }

impl Trend {
    /// The word the page sets large.
    pub fn word(self) -> &'static str {
        match self { Self::Improving => "Improving", Self::Holding => "Holding", Self::Detraining => "Slipping", Self::Unknown => "Not read yet" }
    }
    pub fn code(self) -> &'static str {
        match self { Self::Improving => "improving", Self::Holding => "holding", Self::Detraining => "detraining", Self::Unknown => "unknown" }
    }
}

/// Kotlin `BaseRead`.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct BaseRead { pub trend: Trend, pub reading: String, pub confident: bool }

/// Kotlin `AerobicBase.assess`; `resting_hr` is (at ms, bpm).
pub fn assess(entries: &[CardioEntry], resting_hr: &[(i64, i32)], now_ms: i64) -> BaseRead {
    let pace = pace_trend(entries, now_ms);
    let rhr = resting_hr_trend(resting_hr, now_ms);
    let r = |t, s: &str, c| BaseRead { trend: t, reading: s.into(), confident: c };
    use Trend::*;
    if pace == Improving && rhr != Detraining { r(Improving, "You're covering the same ground faster at the same effort.", true) }
    else if pace == Detraining && rhr != Improving { r(Detraining, "Your pace at the same effort has slipped.", true) }
    else if rhr == Improving { r(Improving, "Your resting heart rate has come down.", false) }
    else if rhr == Detraining { r(Detraining, "Your resting heart rate has drifted up.", false) }
    else if pace == Holding || rhr == Holding { r(Holding, "Your base is holding steady.", pace == Holding) }
    else { r(Unknown, "Not enough comparable sessions yet.", false) }
}

/// Kotlin `paceTrend`: the recent half of the biggest like-for-like group against its earlier half.
pub fn pace_trend(entries: &[CardioEntry], now_ms: i64) -> Trend {
    let mut usable: Vec<&CardioEntry> = entries.iter().filter(|e| e.rest_reason.is_none() && e.distance_km.is_some_and(|d| d > 0.0) && e.duration_min > 0
        && e.conditions.as_deref().is_none_or(|c| c.trim().is_empty()) && e.date >= now_ms - 90 * DAY_MS).collect();
    usable.sort_by_key(|e| e.date);
    if usable.len() < MIN_PACED_SESSIONS * 2 { return Trend::Unknown; }
    // Kotlin groupBy (first-seen order) then maxByOrNull on size: the first biggest group.
    let mut groups: Vec<((String, String), Vec<&CardioEntry>)> = Vec::new();
    for e in usable {
        let k = (e.kind.clone(), e.effort.clone().unwrap_or_else(|| "moderate".into()));
        match groups.iter_mut().find(|g| g.0 == k) { Some(g) => g.1.push(e), None => groups.push((k, vec![e])) }
    }
    let mut best: Option<&Vec<&CardioEntry>> = None;
    for g in &groups { if best.is_none_or(|b| g.1.len() > b.len()) { best = Some(&g.1); } }
    let Some(best) = best else { return Trend::Unknown };
    if best.len() < MIN_PACED_SESSIONS * 2 { return Trend::Unknown; }
    let half = best.len() / 2;
    let pace = |e: &&CardioEntry| e.duration_min as f64 / e.distance_km.unwrap_or(1.0);
    let avg = |v: &[&CardioEntry]| v.iter().map(pace).sum::<f64>() / v.len() as f64;
    let (earlier, recent) = (avg(&best[..half]), avg(&best[half..]));
    if earlier <= 0.0 { return Trend::Unknown; }
    let change = ((recent - earlier) / earlier) * 100.0;
    if change <= -PACE_MOVE_PCT { Trend::Improving } else if change >= PACE_MOVE_PCT { Trend::Detraining } else { Trend::Holding }
}

/// Kotlin `restingHrTrend`: the last fortnight against the month before it.
pub fn resting_hr_trend(samples: &[(i64, i32)], now_ms: i64) -> Trend {
    let recent: Vec<f64> = samples.iter().filter(|s| s.0 >= now_ms - 14 * DAY_MS).map(|s| s.1 as f64).collect();
    let prior: Vec<f64> = samples.iter().filter(|s| s.0 >= now_ms - 45 * DAY_MS && s.0 < now_ms - 14 * DAY_MS).map(|s| s.1 as f64).collect();
    if recent.len() < 5 || prior.len() < 5 { return Trend::Unknown; }
    let delta = recent.iter().sum::<f64>() / recent.len() as f64 - prior.iter().sum::<f64>() / prior.len() as f64;
    if delta <= -2.0 { Trend::Improving } else if delta >= 2.0 { Trend::Detraining } else { Trend::Holding }
}

/// Kotlin `volumeAdvice`.
pub fn volume_advice(r: &BaseRead) -> &'static str {
    match r.trend {
        Trend::Improving => "Hold this volume while it's still paying off.",
        Trend::Holding => "A small increase is worth trying.",
        Trend::Detraining => "Get the easy minutes back before adding anything hard.",
        Trend::Unknown => "Keep logging; a few more comparable sessions and this reads properly.",
    }
}

//! Cardio, Avex RS stage 5 (RS_SPEC 4): the Kotlin `domain/cardio` rules, ported. The activity
//! types and what each records, pace and speed, the bests per type, a week rolled up, pace over
//! time, a session against its own type, the week streak. Pure: no clock, no store.
//!
//! Distance is stored in kilometres, as the Kotlin store and the `cardio` table hold it, and shown
//! in miles (the owner's unit): [`km_to_mi`], [`mi_to_km`] and [`parse_miles`] are the one place it
//! converts. The conditioning plan, the load and the zones are [`plan`]; the aerobic base is
//! [`base`].

use crate::week::{date_of, monday_of, start_of_day_ms, CardioSnap};
use jiff::civil::Date;
use jiff::tz::TimeZone;
use std::collections::{BTreeMap, BTreeSet};

pub mod base;
pub mod plan;

#[cfg(test)]
mod parity;
#[cfg(test)]
mod tests;

/// Kotlin `KM_PER_MILE`.
pub const KM_PER_MILE: f64 = 1.609344;

/// A stored distance in miles (Kotlin `toDisplayDistance(km, useMiles = true)`).
pub fn km_to_mi(km: f64) -> f64 { km / KM_PER_MILE }

/// Miles typed, as the kilometres stored (Kotlin `fromDisplayDistance`).
pub fn mi_to_km(mi: f64) -> f64 { mi * KM_PER_MILE }

/// Kotlin `parseToKm(input, useMiles = true)`: a number in miles, or with "mi" or "km" after it
/// (the unit typed wins); `None` when it is not a number. A negative or non-finite value is `None`
/// too (new: Kotlin left that to the form).
pub fn parse_miles(input: &str) -> Option<f64> {
    let s = input.trim().to_lowercase();
    let (num, km) = if let Some(n) = s.strip_suffix("mi") { (n.trim(), false) } else if let Some(n) = s.strip_suffix("km") { (n.trim(), true) } else { (s.as_str(), false) };
    let v: f64 = num.parse().ok().filter(|v: &f64| v.is_finite() && *v >= 0.0)?;
    Some(if km { v } else { mi_to_km(v) })
}

/// Kotlin `distanceInputValue(km, useMiles = true)`: the miles that seed the distance field, a
/// whole value bare ("3", "2.9").
pub fn distance_input(km: f64) -> String { crate::units::trim_decimal(km_to_mi(km)) }

/// One decimal as Java's `%.1f` writes it (half up on the exact value).
pub fn fmt1(x: f64) -> String {
    let t = x * 10.0;
    if t.fract().abs() == 0.5 { format!("{:.1}", t.round() / 10.0) } else { format!("{x:.1}") }
}

/// Kotlin `distanceNumber(km, useMiles = true)`: "2.9".
pub fn miles_number(km: f64) -> String { fmt1(km_to_mi(km)) }

/// Kotlin `formatDistance(km, useMiles = true)`: "2.9 mi".
pub fn format_miles(km: f64) -> String { format!("{} mi", miles_number(km)) }

/// Kotlin `CardioType`: the twelve fixed types (custom ones are left out, RS_SPEC 9).
#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub enum CardioType { Run, Walk, Treadmill, Cycle, Swim, Row, Hike, Elliptical, Hiit, Yoga, Rest, Other }

/// Kotlin `CardioField`: the per-type field.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum CardioField { Incline, Laps, Elevation }

impl CardioType {
    /// Kotlin's declaration order.
    pub const ALL: [CardioType; 12] = [Self::Run, Self::Walk, Self::Treadmill, Self::Cycle, Self::Swim, Self::Row, Self::Hike,
        Self::Elliptical, Self::Hiit, Self::Yoga, Self::Rest, Self::Other];

    pub fn code(self) -> &'static str {
        match self {
            Self::Run => "run", Self::Walk => "walk", Self::Treadmill => "treadmill", Self::Cycle => "cycle", Self::Swim => "swim",
            Self::Row => "row", Self::Hike => "hike", Self::Elliptical => "elliptical", Self::Hiit => "hiit", Self::Yoga => "yoga",
            Self::Rest => "rest", Self::Other => "other",
        }
    }

    pub fn name(self) -> &'static str {
        match self {
            Self::Run => "Run", Self::Walk => "Walk", Self::Treadmill => "Treadmill", Self::Cycle => "Cycle", Self::Swim => "Swim",
            Self::Row => "Row", Self::Hike => "Hike", Self::Elliptical => "Elliptical", Self::Hiit => "HIIT", Self::Yoga => "Yoga",
            Self::Rest => "Rest Day", Self::Other => "Other",
        }
    }

    /// Kotlin `fromCode`: an unknown code (a Kotlin custom type) is Other.
    pub fn from_code(code: &str) -> CardioType { Self::ALL.into_iter().find(|t| t.code() == code).unwrap_or(Self::Other) }

    /// A known code exactly (the store refuses any other).
    pub fn parse(code: &str) -> Option<CardioType> { Self::ALL.into_iter().find(|t| t.code() == code) }

    pub fn is_rest(self) -> bool { self == Self::Rest }
    /// The interval count shows for HIIT alone.
    pub fn is_hiit(self) -> bool { self == Self::Hiit }

    /// Kotlin `optionalFieldsFor`.
    pub fn fields(self) -> &'static [CardioField] {
        match self {
            Self::Treadmill | Self::Elliptical => &[CardioField::Incline],
            Self::Swim => &[CardioField::Laps],
            Self::Run | Self::Walk | Self::Hike | Self::Cycle => &[CardioField::Elevation],
            _ => &[],
        }
    }

    /// Whether a distance means something for it (new: the log sheet's distance row). Rest, yoga
    /// and HIIT log none.
    pub fn has_distance(self) -> bool { !matches!(self, Self::Rest | Self::Yoga | Self::Hiit) }
}

/// Kotlin `CardioEffort`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Effort { Easy, Moderate, Hard }

impl Effort {
    pub const ALL: [Effort; 3] = [Self::Easy, Self::Moderate, Self::Hard];
    pub fn code(self) -> &'static str { match self { Self::Easy => "easy", Self::Moderate => "moderate", Self::Hard => "hard" } }
    pub fn name(self) -> &'static str { match self { Self::Easy => "Easy", Self::Moderate => "Moderate", Self::Hard => "Hard" } }
    pub fn from_code(c: Option<&str>) -> Option<Effort> { c.and_then(|c| Self::ALL.into_iter().find(|e| e.code() == c)) }
}

/// Kotlin `CardioRestReason`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum RestReason { Planned, Sore, Sick, Busy }

impl RestReason {
    pub const ALL: [RestReason; 4] = [Self::Planned, Self::Sore, Self::Sick, Self::Busy];
    pub fn code(self) -> &'static str { match self { Self::Planned => "planned", Self::Sore => "sore", Self::Sick => "sick", Self::Busy => "busy" } }
    pub fn name(self) -> &'static str { match self { Self::Planned => "Planned", Self::Sore => "Sore", Self::Sick => "Sick", Self::Busy => "Busy" } }
    pub fn from_code(c: Option<&str>) -> Option<RestReason> { c.and_then(|c| Self::ALL.into_iter().find(|e| e.code() == c)) }
}

/// Kotlin `CardioCondition`.
#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
pub enum Condition { Hot, Cold, Rain, Wind }

impl Condition {
    pub const ALL: [Condition; 4] = [Self::Hot, Self::Cold, Self::Rain, Self::Wind];
    pub fn code(self) -> &'static str { match self { Self::Hot => "hot", Self::Cold => "cold", Self::Rain => "rain", Self::Wind => "wind" } }
    pub fn name(self) -> &'static str { match self { Self::Hot => "Hot", Self::Cold => "Cold", Self::Rain => "Rain", Self::Wind => "Wind" } }
    pub fn from_code(c: Option<&str>) -> Option<Condition> { c.and_then(|c| Self::ALL.into_iter().find(|e| e.code() == c)) }

    /// Kotlin `decode`: declaration order, blank and unknown codes dropped.
    pub fn decode(stored: Option<&str>) -> Vec<Condition> {
        let Some(s) = stored.filter(|s| !s.trim().is_empty()) else { return Vec::new() };
        let codes: BTreeSet<Condition> = s.split(',').filter_map(|c| Self::from_code(Some(c.trim()))).collect();
        codes.into_iter().collect()
    }

    /// Kotlin `encode`: declaration order; `None` when empty.
    pub fn encode(set: &[Condition]) -> Option<String> {
        let s = Self::ALL.iter().filter(|c| set.contains(c)).map(|c| c.code()).collect::<Vec<_>>().join(",");
        (!s.is_empty()).then_some(s)
    }
}

/// Kotlin `formatInclinePct`: "6%", "6.5%".
pub fn format_incline_pct(pct: f64) -> String { format!("{}%", crate::units::trim_decimal(pct)) }

/// Kotlin `CardioEntry`, every field a session has.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct CardioEntry {
    pub id: i64,
    /// When it was done (epoch ms).
    pub date: i64,
    /// [`CardioType::code`].
    pub kind: String,
    pub duration_min: i32,
    pub distance_km: Option<f64>,
    pub effort: Option<String>,
    pub rest_reason: Option<String>,
    pub note: Option<String>,
    pub interval_count: Option<i32>,
    pub hr_zone: Option<String>,
    pub incline_pct: Option<f64>,
    pub laps: Option<i32>,
    pub elevation_m: Option<f64>,
    pub conditions: Option<String>,
    /// The planned session it was logged against (`plan:<week>:<weekday>`).
    pub planned_uid: Option<String>,
}

impl CardioEntry {
    pub fn kind(&self) -> CardioType { CardioType::from_code(&self.kind) }
    fn is_active(&self) -> bool { self.kind != "rest" }

    /// What the coach reads of it.
    pub fn snap(&self) -> CardioSnap {
        CardioSnap { date: self.date, kind: self.kind.clone(), duration_min: self.duration_min, effort: self.effort.clone(),
            rest_reason: self.rest_reason.clone(), hr_zone: self.hr_zone.clone() }
    }
}

// ── Pace and speed ───────────────────────────────────────────────────────────

/// Kotlin `paceSecPerUnit`: whole seconds per mile (or km), rounded once from the raw figures.
pub fn pace_sec_per_unit(duration_min: i32, distance_km: Option<f64>, miles: bool) -> Option<i32> {
    let km = distance_km.filter(|d| *d > 0.0)?;
    if duration_min <= 0 { return None; }
    let d = if miles { km_to_mi(km) } else { km };
    Some(crate::week::round_half_up(duration_min as f64 * 60.0 / d) as i32)
}

/// Kotlin `paceSecPerKm`.
pub fn pace_sec_per_km(duration_min: i32, distance_km: Option<f64>) -> Option<i32> { pace_sec_per_unit(duration_min, distance_km, false) }

/// Kotlin `formatPaceSec`: "M:SS".
pub fn format_pace_sec(sec: i32) -> String { format!("{}:{:02}", sec / 60, sec % 60) }

/// Kotlin `pacePerUnit`.
pub fn pace_per_unit(duration_min: i32, distance_km: Option<f64>, miles: bool) -> Option<String> {
    pace_sec_per_unit(duration_min, distance_km, miles).map(format_pace_sec)
}

/// Kotlin `readsAsSpeed`: a ride reads as a speed.
pub fn reads_as_speed(code: &str) -> bool { code == "cycle" }

/// Kotlin `speedPerHour`.
pub fn speed_per_hour(duration_min: i32, distance_km: Option<f64>, miles: bool) -> Option<f64> {
    let km = distance_km.filter(|d| *d > 0.0)?;
    if duration_min <= 0 { return None; }
    Some(if miles { km_to_mi(km) } else { km } / (duration_min as f64 / 60.0))
}

fn paced(e: &CardioEntry) -> bool { e.kind != "rest" && e.distance_km.unwrap_or(0.0) > 0.0 && e.duration_min > 0 }

// ── Records ──────────────────────────────────────────────────────────────────

/// Kotlin `CardioActivityRecord`.
#[derive(Debug, Clone, PartialEq)]
pub struct ActivityRecord {
    pub kind: String,
    pub sessions: usize,
    pub longest: CardioEntry,
    pub fastest: CardioEntry,
}

fn group_by_kind<'a>(entries: impl Iterator<Item = &'a CardioEntry>) -> Vec<(String, Vec<&'a CardioEntry>)> {
    // Kotlin's groupBy keeps first-seen order; the callers sort it after.
    let mut out: Vec<(String, Vec<&CardioEntry>)> = Vec::new();
    for e in entries {
        match out.iter_mut().find(|(k, _)| *k == e.kind) {
            Some((_, v)) => v.push(e),
            None => out.push((e.kind.clone(), vec![e])),
        }
    }
    out
}

/// Kotlin `maxByOrNull`: the first of the greatest.
fn max_by<T: Copy, F: Fn(&T) -> f64>(v: &[T], f: F) -> Option<T> {
    let mut best: Option<(T, f64)> = None;
    for x in v { let k = f(x); if best.as_ref().is_none_or(|b| k > b.1) { best = Some((*x, k)); } }
    best.map(|b| b.0)
}
/// Kotlin `minByOrNull`: the first of the least.
fn min_by<T: Copy, F: Fn(&T) -> f64>(v: &[T], f: F) -> Option<T> {
    let mut best: Option<(T, f64)> = None;
    for x in v { let k = f(x); if best.as_ref().is_none_or(|b| k < b.1) { best = Some((*x, k)); } }
    best.map(|b| b.0)
}

/// Kotlin `cardioActivityRecords`: per type with a distance session, most-logged first.
pub fn activity_records(entries: &[CardioEntry]) -> Vec<ActivityRecord> {
    let mut out: Vec<ActivityRecord> = group_by_kind(entries.iter().filter(|e| paced(e))).into_iter().filter_map(|(kind, g)| {
        let longest = max_by(&g, |e| e.distance_km.unwrap_or(0.0))?;
        let fastest = min_by(&g, |e| pace_sec_per_km(e.duration_min, e.distance_km).unwrap_or(i32::MAX) as f64)?;
        Some(ActivityRecord { kind, sessions: g.len(), longest: longest.clone(), fastest: fastest.clone() })
    }).collect();
    out.sort_by(|a, b| b.sessions.cmp(&a.sessions).then_with(|| a.kind.cmp(&b.kind)));
    out
}

// ── A week rolled up ─────────────────────────────────────────────────────────

/// Kotlin `CardioWeekAggregate`.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct WeekAggregate {
    pub days: usize,
    pub sessions: usize,
    pub minutes: i32,
    pub distance_km: f64,
    pub paced_minutes: i32,
    /// Monday first.
    pub per_day_minutes: [i32; 7],
    /// Busiest first.
    pub minutes_by_type: Vec<(CardioType, i32)>,
}

/// Kotlin `cardioWeekAggregate`: the active entries of the Monday-to-Sunday week from `week_start_ms`.
pub fn week_aggregate(entries: &[CardioEntry], week_start_ms: i64, tz: &TimeZone) -> WeekAggregate {
    let start = date_of(week_start_ms, tz);
    let mut a = WeekAggregate::default();
    let mut by_type: Vec<(CardioType, i32)> = Vec::new();
    let mut active = BTreeSet::new();
    for e in entries.iter().filter(|e| e.is_active()) {
        let d = date_of(e.date, tz);
        let idx = crate::week::days_between_dates(start, d);
        if !(0..=6).contains(&idx) { continue; }
        a.per_day_minutes[idx as usize] += e.duration_min;
        a.minutes += e.duration_min;
        a.distance_km += e.distance_km.unwrap_or(0.0);
        if e.distance_km.unwrap_or(0.0) > 0.0 { a.paced_minutes += e.duration_min; }
        a.sessions += 1;
        active.insert(d);
        let t = e.kind();
        match by_type.iter_mut().find(|x| x.0 == t) { Some(x) => x.1 += e.duration_min, None => by_type.push((t, e.duration_min)) }
    }
    a.days = active.len();
    // Kotlin sortedByDescending is stable.
    by_type.sort_by_key(|x| std::cmp::Reverse(x.1));
    a.minutes_by_type = by_type;
    a
}

// ── Pace over time ───────────────────────────────────────────────────────────

/// Kotlin `CardioPacePoint`.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct PacePoint { pub date_ms: i64, pub duration_min: i32, pub distance_km: f64 }

/// Kotlin `CardioPaceSeries`.
#[derive(Debug, Clone, PartialEq)]
pub struct PaceSeries { pub kind: String, pub points: Vec<PacePoint> }

/// Kotlin `cardioPaceSeries`: per type with two paced sessions or more, oldest first.
pub fn pace_series(entries: &[CardioEntry]) -> Vec<PaceSeries> {
    let mut out: Vec<PaceSeries> = group_by_kind(entries.iter().filter(|e| paced(e))).into_iter().filter_map(|(kind, mut g)| {
        g.sort_by_key(|e| e.date);
        let points: Vec<PacePoint> = g.iter().map(|e| PacePoint { date_ms: e.date, duration_min: e.duration_min, distance_km: e.distance_km.unwrap_or(0.0) }).collect();
        (points.len() >= 2).then_some(PaceSeries { kind, points })
    }).collect();
    out.sort_by(|a, b| b.points.len().cmp(&a.points.len()).then_with(|| a.kind.cmp(&b.kind)));
    out
}

/// Kotlin `CardioPaceWindow`: (date, seconds per mile or miles an hour).
#[derive(Debug, Clone, PartialEq)]
pub struct PaceWindow { pub points: Vec<(i64, f64)>, pub start_ms: i64, pub end_ms: i64, pub all_time: bool, pub speed: bool }

/// Kotlin `cardioPaceWindow`: the last `weeks` weeks, or all of it when they hold fewer than two.
pub fn pace_window(series: &PaceSeries, today_start_ms: i64, miles: bool, weeks: i64) -> Option<PaceWindow> {
    let speed = reads_as_speed(&series.kind);
    let all: Vec<(i64, f64)> = series.points.iter().filter_map(|p| {
        let v = if speed { speed_per_hour(p.duration_min, Some(p.distance_km), miles) } else { pace_sec_per_unit(p.duration_min, Some(p.distance_km), miles).map(f64::from) };
        v.map(|v| (p.date_ms, v))
    }).collect();
    if all.len() < 2 { return None; }
    let end = today_start_ms + crate::week::DAY_MS;
    let start = end - weeks * 7 * crate::week::DAY_MS;
    let inside: Vec<(i64, f64)> = all.iter().copied().filter(|p| p.0 >= start).collect();
    Some(if inside.len() >= 2 { PaceWindow { points: inside, start_ms: start, end_ms: end, all_time: false, speed } }
        else { PaceWindow { start_ms: all[0].0, end_ms: end.max(all[all.len() - 1].0), points: all, all_time: true, speed } })
}

// ── A session against its own type ───────────────────────────────────────────

/// Kotlin `CardioSessionCompare`.
#[derive(Debug, Clone, PartialEq)]
pub struct SessionCompare {
    pub best_pace: Option<CardioEntry>,
    pub is_pace_best: bool,
    pub best_other_distance_km: Option<f64>,
    pub is_distance_best: bool,
    pub previous: Option<CardioEntry>,
}

/// Kotlin `compareCardioSession`.
pub fn compare_session(entry: &CardioEntry, all: &[CardioEntry]) -> Option<SessionCompare> {
    if entry.kind().is_rest() { return None; }
    let others: Vec<&CardioEntry> = all.iter().filter(|e| e.kind == entry.kind && e.id != entry.id).collect();
    if others.is_empty() { return None; }
    let mine = pace_sec_per_km(entry.duration_min, entry.distance_km);
    let paced: Vec<(&CardioEntry, i32)> = others.iter().filter_map(|e| pace_sec_per_km(e.duration_min, e.distance_km).map(|p| (*e, p))).collect();
    let best = min_by(&paced, |x| x.1 as f64);
    let my_d = entry.distance_km.filter(|d| *d > 0.0);
    let best_d = others.iter().filter_map(|e| e.distance_km.filter(|d| *d > 0.0)).fold(None, |m: Option<f64>, d| Some(m.map_or(d, |m| m.max(d))));
    let previous = max_by(&others.iter().copied().filter(|e| e.date < entry.date).collect::<Vec<_>>(), |e| e.date as f64).cloned();
    Some(SessionCompare {
        best_pace: best.map(|b| b.0.clone()),
        is_pace_best: mine.is_some_and(|m| best.is_none_or(|b| m <= b.1)),
        best_other_distance_km: best_d,
        is_distance_best: my_d.is_some_and(|m| best_d.is_none_or(|b| m >= b)),
        previous,
    })
}

// ── The readings the tab draws (Kotlin `CardioReadings`) ─────────────────────

/// Kotlin `cardioWeekStreak`: weeks in a row with a session, to this week or last.
pub fn week_streak(entries: &[CardioEntry], tz: &TimeZone, today: Date) -> usize {
    let weeks: BTreeSet<Date> = entries.iter().filter(|e| e.is_active()).map(|e| monday_of(date_of(e.date, tz))).collect();
    let this = monday_of(today);
    let mut cursor = if weeks.contains(&this) { this } else if weeks.contains(&crate::week::plus_days(this, -7)) { crate::week::plus_days(this, -7) } else { return 0 };
    let mut n = 0;
    while weeks.contains(&cursor) { n += 1; cursor = crate::week::plus_days(cursor, -7); }
    n
}

/// Kotlin `lastWeekToDateKm`: last week's distance up to the same weekday as `today`.
pub fn last_week_to_date_km(entries: &[CardioEntry], tz: &TimeZone, today: Date) -> f64 {
    let from = crate::week::plus_days(monday_of(today), -7);
    let to = crate::week::plus_days(today, -7);
    entries.iter().filter(|e| e.is_active()).filter(|e| { let d = date_of(e.date, tz); d >= from && d <= to }).map(|e| e.distance_km.unwrap_or(0.0)).fold(0.0, |a, b| a + b)
}

/// Kotlin `recentCardioTypes`: the latest distinct types, newest first.
pub fn recent_types(entries: &[CardioEntry], limit: usize) -> Vec<String> {
    let mut v: Vec<&CardioEntry> = entries.iter().filter(|e| e.is_active()).collect();
    v.sort_by_key(|e| std::cmp::Reverse(e.date));
    let mut out: Vec<String> = Vec::new();
    for e in v {
        if !out.contains(&e.kind) { out.push(e.kind.clone()); }
        if out.len() == limit { break; }
    }
    out
}

/// Kotlin `CardioBests`.
#[derive(Debug, Clone, PartialEq)]
pub struct Bests {
    pub fastest: Option<CardioEntry>,
    pub longest: Option<CardioEntry>,
    pub best_week_km: f64,
    /// That week's Monday, epoch ms.
    pub best_week_start_ms: Option<i64>,
}

/// Kotlin `cardioBests`: one type's fastest, longest and biggest week.
pub fn bests(entries: &[CardioEntry], code: &str, tz: &TimeZone) -> Option<Bests> {
    let p: Vec<&CardioEntry> = entries.iter().filter(|e| e.kind == code && e.distance_km.unwrap_or(0.0) > 0.0 && e.duration_min > 0).collect();
    if p.is_empty() { return None; }
    let fastest = min_by(&p, |e| pace_sec_per_km(e.duration_min, e.distance_km).unwrap_or(i32::MAX) as f64).cloned();
    let longest = max_by(&p, |e| e.distance_km.unwrap_or(0.0)).cloned();
    // Kotlin groupBy then maxByOrNull over a LinkedHashMap: first-seen week wins a tie.
    let mut weeks: Vec<(Date, f64)> = Vec::new();
    for e in &p {
        let m = monday_of(date_of(e.date, tz));
        match weeks.iter_mut().find(|w| w.0 == m) { Some(w) => w.1 += e.distance_km.unwrap_or(0.0), None => weeks.push((m, e.distance_km.unwrap_or(0.0))) }
    }
    let best = max_by(&weeks.iter().collect::<Vec<_>>(), |w| w.1).copied();
    Some(Bests { fastest, longest, best_week_km: best.map_or(0.0, |b| b.1), best_week_start_ms: best.map(|b| start_of_day_ms(b.0, tz)) })
}

/// Minutes per Monday-to-Sunday week, the newest last: `weeks` weeks ending with `today`'s.
pub fn weekly_minutes(entries: &[CardioEntry], tz: &TimeZone, today: Date, weeks: usize) -> Vec<i32> {
    let this = monday_of(today);
    let mut m: BTreeMap<Date, i32> = BTreeMap::new();
    for e in entries.iter().filter(|e| e.is_active()) { *m.entry(monday_of(date_of(e.date, tz))).or_default() += e.duration_min; }
    (0..weeks).rev().map(|i| m.get(&crate::week::plus_days(this, -7 * i as i64)).copied().unwrap_or(0)).collect()
}

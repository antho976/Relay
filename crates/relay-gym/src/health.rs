//! Stage 9: what Avex RS asks Health Connect for, and how its answer becomes store rows. Pure: the
//! Java shell (`HealthReader.java`) only carries a request out and hands back the raw records as
//! the line format below; every decision (which kinds, which window, which night a sleep belongs to,
//! naps, overlapping sessions from two sources, de-duplication) is here, tested off the phone.
//!
//! Avex RS only reads. The Kotlin app's `HealthConnectManager.readRecovery` is the model for the
//! signals: sleep sessions (corrupt ones dropped, a span capped at 16 hours), resting heart rate
//! (20 to 240 bpm), HRV RMSSD (0 to 500 ms), steps as Health Connect's own per-day aggregate (so a
//! phone and a watch counting the same walk count once), weight, and recorded exercise sessions.

use crate::week::{date_of, start_of_day_ms, HOUR_MS};
use jiff::civil::Date;
use jiff::tz::TimeZone;

/// What is read, one Health Connect record type each.
#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub enum Kind {
    Sleep,
    RestingHr,
    Hrv,
    Steps,
    Weight,
    Exercise,
}

impl Kind {
    pub const ALL: [Kind; 6] = [Kind::Sleep, Kind::RestingHr, Kind::Hrv, Kind::Steps, Kind::Weight, Kind::Exercise];

    /// The code in the line format and in the store.
    pub fn code(self) -> &'static str {
        match self {
            Kind::Sleep => "sleep",
            Kind::RestingHr => "resting_hr",
            Kind::Hrv => "hrv",
            Kind::Steps => "steps",
            Kind::Weight => "weight",
            Kind::Exercise => "exercise",
        }
    }

    pub fn parse(s: &str) -> Option<Kind> {
        Kind::ALL.into_iter().find(|k| k.code() == s)
    }

    /// The Android read permission behind it (the manifest declares exactly these).
    pub fn permission(self) -> &'static str {
        match self {
            Kind::Sleep => "android.permission.health.READ_SLEEP",
            Kind::RestingHr => "android.permission.health.READ_RESTING_HEART_RATE",
            Kind::Hrv => "android.permission.health.READ_HEART_RATE_VARIABILITY",
            Kind::Steps => "android.permission.health.READ_STEPS",
            Kind::Weight => "android.permission.health.READ_WEIGHT",
            Kind::Exercise => "android.permission.health.READ_EXERCISE",
        }
    }

    /// Daily readings (the `health_reading` table) as against rows of `bodyweight` / `cardio`.
    pub fn is_daily(self) -> bool {
        matches!(self, Kind::Sleep | Kind::RestingHr | Kind::Hrv | Kind::Steps)
    }
}

/// Health Connect as the shell found it.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct Access {
    /// The platform API is there (Android 14 and later) and Health Connect answers.
    pub available: bool,
    /// The kinds whose read permission is granted.
    pub granted: Vec<Kind>,
}

impl Access {
    /// From the shell's answer: "" when unavailable, else "ok" then the granted kinds' codes,
    /// comma separated ("ok,sleep,steps").
    pub fn parse(s: &str) -> Access {
        let mut parts = s.split(',').map(str::trim);
        if parts.next() != Some("ok") {
            return Access::default();
        }
        let mut granted: Vec<Kind> = parts.filter_map(Kind::parse).collect();
        granted.sort();
        granted.dedup();
        Access { available: true, granted }
    }
}

/// At most one read every this long (the request below waits out the rest).
pub const READ_EVERY_MS: i64 = 3 * HOUR_MS;
/// The first read reaches this far back: the fatigue window (14 days) and the month before it
/// that the resting heart rate and HRV baselines need. Health Connect itself hands over at most the
/// 30 days before the first grant without the history permission, which Avex RS does not ask for.
pub const FIRST_READ_DAYS: i64 = 45;
/// A later read starts this many days before the last one ended: a watch that synced late, a
/// night finished after the last read, a step count still climbing.
pub const OVERLAP_DAYS: i64 = 2;
/// A sleep that ends on a date starts at most this long before that date's midnight, so a sleep
/// read reaches this much further back than the dates it replaces.
pub const NIGHT_REACH_MS: i64 = 16 * HOUR_MS;

/// One kind to read: records in `[from_ms, to_ms)`; the dates it replaces start at `from`.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Read {
    pub kind: Kind,
    /// The first date whose rows this read replaces (local midnight of it is the range's start,
    /// sleep reaching [`NIGHT_REACH_MS`] further back).
    pub from: Date,
    pub from_ms: i64,
    pub to_ms: i64,
}

/// What to ask Health Connect for: nothing unless it is there, at least one kind is granted, and
/// the last read of some granted kind is [`READ_EVERY_MS`] old (or there was none). `last` is when
/// each kind was last read successfully. `foreground`: the app is on the screen (reads happen only
/// when it comes to the front). The request is what the shell sends, one line per kind:
/// `<kind>\t<from_ms>\t<to_ms>`.
pub fn request(last: &[(Kind, i64)], access: &Access, foreground: bool, now: i64, tz: &TimeZone) -> Vec<Read> {
    if !access.available || !foreground {
        return Vec::new();
    }
    let today = date_of(now, tz);
    let mut out = Vec::new();
    for &kind in &access.granted {
        let at = last.iter().find(|(k, _)| *k == kind).map(|(_, at)| *at);
        if at.is_some_and(|at| now - at < READ_EVERY_MS && at <= now) {
            continue;
        }
        let from = match at.filter(|at| *at <= now) {
            Some(at) => crate::week::plus_days(date_of(at, tz), -OVERLAP_DAYS).max(crate::week::plus_days(today, -FIRST_READ_DAYS)),
            None => crate::week::plus_days(today, -FIRST_READ_DAYS),
        };
        let start = start_of_day_ms(from, tz);
        let from_ms = if kind == Kind::Sleep { start - NIGHT_REACH_MS } else { start };
        out.push(Read { kind, from, from_ms, to_ms: now });
    }
    // Once one kind is due the others ride along when they are close (half the interval), so a
    // read is one trip into Health Connect rather than one a kind.
    if !out.is_empty() {
        for &kind in &access.granted {
            if out.iter().any(|r| r.kind == kind) { continue; }
            let at = last.iter().find(|(k, _)| *k == kind).map(|(_, at)| *at).unwrap_or(now);
            if now - at >= READ_EVERY_MS / 2 {
                let from = crate::week::plus_days(date_of(at, tz), -OVERLAP_DAYS);
                let start = start_of_day_ms(from, tz);
                out.push(Read { kind, from, from_ms: if kind == Kind::Sleep { start - NIGHT_REACH_MS } else { start }, to_ms: now });
            }
        }
        out.sort_by_key(|r| r.kind);
    }
    out
}

/// The request as the shell takes it.
pub fn encode_request(reads: &[Read]) -> String {
    reads.iter().map(|r| format!("{}\t{}\t{}\n", r.kind.code(), r.from_ms, r.to_ms)).collect()
}

/// One raw record from the shell. Times are epoch ms.
#[derive(Debug, Clone, PartialEq)]
pub enum Record {
    Sleep { start: i64, end: i64, origin: String },
    RestingHr { at: i64, bpm: f64 },
    Hrv { at: i64, rmssd_ms: f64 },
    /// Health Connect's aggregate for one local day, its start.
    Steps { day_start: i64, count: i64 },
    Weight { at: i64, kg: f64, id: String },
    Exercise { start: i64, end: i64, exercise_type: i32, id: String, origin: String, title: String },
}

/// The shell's whole answer: the records, and for each kind read without error, its range
/// (`done`). A kind that failed (`fail`) or was not granted any more is simply absent: its rows
/// are left as they are and its last-read time does not move, so it is asked again next time.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Answer {
    pub records: Vec<Record>,
    pub done: Vec<(Kind, i64, i64)>,
    pub failed: Vec<(Kind, String)>,
}

/// Reads the shell's answer, one record a line, tab separated:
///
/// ```text
/// sleep    <start> <end> <origin package>
/// resting_hr <at> <bpm>
/// hrv      <at> <rmssd ms>
/// steps    <local day start> <count>
/// weight   <at> <kg> <record id>
/// exercise <start> <end> <type> <record id> <origin package> <title>
/// done     <kind> <from> <to>
/// fail     <kind> <why>
/// ```
///
/// A line that does not read is skipped (one corrupt record never loses the rest).
pub fn parse(text: &str) -> Answer {
    let mut a = Answer::default();
    for line in text.lines() {
        let f: Vec<&str> = line.split('\t').collect();
        let int = |i: usize| f.get(i).and_then(|s| s.trim().parse::<i64>().ok());
        let num = |i: usize| f.get(i).and_then(|s| s.trim().parse::<f64>().ok()).filter(|v| v.is_finite());
        let text = |i: usize| f.get(i).map(|s| s.to_string()).unwrap_or_default();
        let rec = match f[0] {
            "sleep" => (|| Some(Record::Sleep { start: int(1)?, end: int(2)?, origin: text(3) }))(),
            "resting_hr" => (|| Some(Record::RestingHr { at: int(1)?, bpm: num(2)? }))(),
            "hrv" => (|| Some(Record::Hrv { at: int(1)?, rmssd_ms: num(2)? }))(),
            "steps" => (|| Some(Record::Steps { day_start: int(1)?, count: int(2)? }))(),
            "weight" => (|| Some(Record::Weight { at: int(1)?, kg: num(2)?, id: text(3) }))(),
            "exercise" => (|| Some(Record::Exercise { start: int(1)?, end: int(2)?, exercise_type: int(3)? as i32, id: text(4), origin: text(5), title: text(6) }))(),
            "done" => {
                if let (Some(k), Some(from), Some(to)) = (f.get(1).and_then(|k| Kind::parse(k)), int(2), int(3)) {
                    a.done.push((k, from, to));
                }
                None
            }
            "fail" => {
                if let Some(k) = f.get(1).and_then(|k| Kind::parse(k)) {
                    a.failed.push((k, text(2)));
                }
                None
            }
            _ => None,
        };
        a.records.extend(rec);
    }
    a
}

/// One day's reading for the `health_reading` table.
#[derive(Debug, Clone, PartialEq)]
pub struct DayReading {
    pub date: Date,
    pub kind: Kind,
    /// Sleep minutes, bpm, RMSSD ms, steps.
    pub value: f64,
    /// When it was taken: the night's end, the day's last sample, the day's start for steps.
    pub at: i64,
}

/// One weigh-in for `bodyweight` (one a date, the date's latest).
#[derive(Debug, Clone, PartialEq)]
pub struct Weigh {
    pub date: Date,
    pub lb: f64,
    pub at: i64,
}

/// One recorded session for `cardio`, keyed by Health Connect's record id.
#[derive(Debug, Clone, PartialEq)]
pub struct Session {
    pub id: String,
    pub start: i64,
    pub minutes: i32,
    /// `cardio.type` code.
    pub kind: &'static str,
    pub title: String,
}

/// The answer turned into store rows, with the dates each daily kind replaces.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Rows {
    pub readings: Vec<DayReading>,
    /// The daily kinds read, and the first date each replaces (to today).
    pub replaces: Vec<(Kind, Date)>,
    pub weights: Vec<Weigh>,
    pub sessions: Vec<Session>,
    /// Kinds read without error, and when the read ran up to.
    pub read: Vec<(Kind, i64)>,
}

/// Kotlin's caps (`HealthConnectManager`): a longer "night" is a forgotten wearable.
pub const MAX_SLEEP_MIN: i64 = 16 * 60;
pub const MIN_BPM: f64 = 20.0;
pub const MAX_BPM: f64 = 240.0;
pub const MAX_RMSSD_MS: f64 = 500.0;
/// A nap: shorter than this and ending between [`NAP_FROM_HOUR`] and [`NAP_TO_HOUR`] local time.
/// It is not the night's sleep: the readiness line and the sleep-debt average read nights.
pub const NAP_MAX_MIN: i64 = 3 * 60;
pub const NAP_FROM_HOUR: i8 = 10;
pub const NAP_TO_HOUR: i8 = 20;
/// A recorded session shorter than this is not a cardio session (an accidental start).
pub const MIN_SESSION_MIN: i64 = 5;
const LB_PER_KG: f64 = 2.204_622_621_8;

/// Health Connect's `ExerciseSessionType` to Avex's cardio type, Kotlin's `HcExerciseTypes
/// .toCardioCode`. Anything else (strength training above all: that is the gym workout itself) is
/// not brought in, where Kotlin offered it as Other.
pub fn cardio_kind(exercise_type: i32) -> Option<&'static str> {
    Some(match exercise_type {
        56 => "run",
        57 => "treadmill",
        79 => "walk",
        8 | 9 => "cycle",
        73 | 74 => "swim",
        53 | 54 => "row",
        37 => "hike",
        25 => "elliptical",
        36 => "hiit",
        83 => "yoga",
        _ => return None,
    })
}

fn hour_of(ms: i64, tz: &TimeZone) -> i8 {
    jiff::Timestamp::from_millisecond(ms).map(|t| t.to_zoned(tz.clone()).hour()).unwrap_or(0)
}

/// One date's samples of one kind: values, sleep spans, the latest instant.
type Day = (Vec<f64>, Vec<(i64, i64)>, i64);

/// Total minutes covered by a set of intervals, overlaps counted once.
fn union_minutes(mut v: Vec<(i64, i64)>) -> i64 {
    v.sort();
    let mut total = 0;
    let mut cur: Option<(i64, i64)> = None;
    for (s, e) in v {
        match cur {
            Some((cs, ce)) if s <= ce => cur = Some((cs, ce.max(e))),
            Some((cs, ce)) => {
                total += ce - cs;
                cur = Some((s, e));
            }
            None => cur = Some((s, e)),
        }
    }
    if let Some((cs, ce)) = cur {
        total += ce - cs;
    }
    total / 60_000
}

/// The answer as rows, in `tz`:
/// - **Sleep** belongs to the date it ends on (Kotlin's attribution: the morning you wake), every
///   session ending that date counted together, so a night the watch split in two is one night;
///   two sources recording the same night (the phone and the watch) are counted once, as the union
///   of their spans; a nap ([`NAP_MAX_MIN`], ending in the afternoon) is left out.
/// - **Resting heart rate** and **HRV**: the date's samples averaged, out-of-range ones dropped.
/// - **Steps**: Health Connect's own daily total, as is.
/// - A date with nothing has no row (never a zero), and only dates inside a read kind's range are
///   written, so a read never half-replaces a date it did not cover.
/// - **Weight**: the date's latest, in pounds. **Sessions**: mapped cardio types only, at least
///   [`MIN_SESSION_MIN`] minutes; the same session from two sources (same type, overlapping by
///   more than half of the shorter) is brought in once, the longer.
pub fn rows(answer: &Answer, tz: &TimeZone) -> Rows {
    let mut out = Rows::default();
    let done = |k: Kind| answer.done.iter().find(|d| d.0 == k).copied();
    for (k, from, to) in &answer.done {
        out.read.push((*k, *to));
        if k.is_daily() {
            let first = if *k == Kind::Sleep { date_of(from + NIGHT_REACH_MS, tz) } else { date_of(*from, tz) };
            out.replaces.push((*k, first));
        }
    }
    let covers = |k: Kind, d: Date| out.replaces.iter().any(|(rk, first)| *rk == k && d >= *first);
    let mut by_date: std::collections::BTreeMap<(Date, Kind), Day> = Default::default();
    for r in &answer.records {
        match r {
            Record::Sleep { start, end, .. } if done(Kind::Sleep).is_some() => {
                let mins = (end - start) / 60_000;
                if mins <= 0 { continue; }
                let end = (*start + mins.min(MAX_SLEEP_MIN) * 60_000).min(*end);
                let h = hour_of(end, tz);
                if mins < NAP_MAX_MIN && (NAP_FROM_HOUR..NAP_TO_HOUR).contains(&h) { continue; }
                let d = date_of(end, tz);
                if !covers(Kind::Sleep, d) { continue; }
                let e = by_date.entry((d, Kind::Sleep)).or_default();
                e.1.push((*start, end));
                e.2 = e.2.max(end);
            }
            Record::RestingHr { at, bpm } if done(Kind::RestingHr).is_some() && (MIN_BPM..=MAX_BPM).contains(bpm) => {
                let d = date_of(*at, tz);
                if !covers(Kind::RestingHr, d) { continue; }
                let e = by_date.entry((d, Kind::RestingHr)).or_default();
                e.0.push(*bpm);
                e.2 = e.2.max(*at);
            }
            Record::Hrv { at, rmssd_ms } if done(Kind::Hrv).is_some() && *rmssd_ms > 0.0 && *rmssd_ms < MAX_RMSSD_MS => {
                let d = date_of(*at, tz);
                if !covers(Kind::Hrv, d) { continue; }
                let e = by_date.entry((d, Kind::Hrv)).or_default();
                e.0.push(*rmssd_ms);
                e.2 = e.2.max(*at);
            }
            Record::Steps { day_start, count } if done(Kind::Steps).is_some() && *count >= 0 => {
                let d = date_of(*day_start, tz);
                if !covers(Kind::Steps, d) { continue; }
                let e = by_date.entry((d, Kind::Steps)).or_default();
                e.0.push(*count as f64);
                e.2 = start_of_day_ms(d, tz);
            }
            Record::Weight { at, kg, .. } if done(Kind::Weight).is_some() && *kg > 0.0 && *kg < 320.0 => {
                let d = date_of(*at, tz);
                let lb = (kg * LB_PER_KG * 10.0).round() / 10.0;
                match out.weights.iter_mut().find(|w| w.date == d) {
                    Some(w) if w.at >= *at => {}
                    Some(w) => *w = Weigh { date: d, lb, at: *at },
                    None => out.weights.push(Weigh { date: d, lb, at: *at }),
                }
            }
            Record::Exercise { start, end, exercise_type, id, title, .. } if done(Kind::Exercise).is_some() && !id.is_empty() => {
                let Some(kind) = cardio_kind(*exercise_type) else { continue };
                let minutes = (end - start) / 60_000;
                if !(MIN_SESSION_MIN..=24 * 60).contains(&minutes) { continue; }
                let s = Session { id: id.clone(), start: *start, minutes: minutes as i32, kind, title: title.clone() };
                let same = out.sessions.iter().position(|o| {
                    let (os, oe) = (o.start, o.start + o.minutes as i64 * 60_000);
                    let overlap = oe.min(*end) - os.max(*start);
                    o.kind == kind && overlap * 2 > (o.minutes as i64).min(minutes) * 60_000
                });
                match same {
                    Some(i) if out.sessions[i].minutes >= s.minutes => {}
                    Some(i) => out.sessions[i] = s,
                    None => out.sessions.push(s),
                }
            }
            _ => {}
        }
    }
    for ((date, kind), (vals, spans, at)) in by_date {
        let value = match kind {
            Kind::Sleep => union_minutes(spans).min(MAX_SLEEP_MIN) as f64,
            Kind::Steps => vals.iter().sum(),
            _ => (vals.iter().sum::<f64>() / vals.len() as f64 * 10.0).round() / 10.0,
        };
        if kind == Kind::Sleep && value <= 0.0 { continue; }
        out.readings.push(DayReading { date, kind, value, at });
    }
    out.weights.sort_by_key(|w| w.date);
    out.sessions.sort_by_key(|s| s.start);
    out
}

/// The readings as the coach's [`crate::week::HealthSnap`]: sleep by the night's end, resting
/// heart rate and HRV by their day's last sample, steps by the day's start.
pub fn snap(readings: &[DayReading]) -> crate::week::HealthSnap {
    let mut h = crate::week::HealthSnap::default();
    for r in readings {
        match r.kind {
            Kind::Sleep => h.sleep_nights.push((r.at, r.value.round() as i32)),
            Kind::RestingHr => h.resting_hr.push((r.at, r.value.round() as i32)),
            Kind::Hrv => h.hrv.push((r.at, r.value)),
            Kind::Steps => h.daily_steps.push((r.at, r.value.round() as i32)),
            _ => {}
        }
    }
    h
}

/// Profile › Body's "From the watch": the last seven dates' average of each reading against the
/// seven before (RS_SPEC 6, "against the period before"); `None` where the last seven have none.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct WatchWeek {
    /// Average minutes a night, and the change in minutes.
    pub sleep: Option<(f64, Option<f64>)>,
    pub resting_hr: Option<(f64, Option<f64>)>,
    /// Average ms, and the change in percent.
    pub hrv: Option<(f64, Option<f64>)>,
    pub steps: Option<(f64, Option<f64>)>,
    /// Nights with sleep in the last seven.
    pub nights: usize,
}

impl WatchWeek {
    pub fn is_empty(&self) -> bool {
        self.sleep.is_none() && self.resting_hr.is_none() && self.hrv.is_none() && self.steps.is_none()
    }
}

/// [`WatchWeek`] for the seven dates ending `today`.
pub fn watch_week(readings: &[DayReading], today: Date) -> WatchWeek {
    let avg = |k: Kind, from: i64, to: i64| -> Option<f64> {
        let v: Vec<f64> = readings.iter().filter(|r| r.kind == k)
            .filter(|r| (from..=to).contains(&(crate::week::epoch_day(today) - crate::week::epoch_day(r.date)))).map(|r| r.value).collect();
        (!v.is_empty()).then(|| v.iter().sum::<f64>() / v.len() as f64)
    };
    let pair = |k: Kind, pct: bool| avg(k, 0, 6).map(|now| (now, avg(k, 7, 13).map(|before| if pct { (now - before) / before * 100.0 } else { now - before })));
    WatchWeek {
        sleep: pair(Kind::Sleep, false),
        resting_hr: pair(Kind::RestingHr, false),
        hrv: pair(Kind::Hrv, true),
        steps: pair(Kind::Steps, false),
        nights: readings.iter().filter(|r| r.kind == Kind::Sleep && (0..=6).contains(&(crate::week::epoch_day(today) - crate::week::epoch_day(r.date)))).count(),
    }
}

/// How far back the store's readings are handed to the coach (its baselines reach 44 days).
pub const SNAP_DAYS: i64 = 60;

#[cfg(test)]
mod tests;

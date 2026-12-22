//! The coach's slow loops (Avex RS stage 3, second half; RS_SPEC 1.3 and 1.4): the weekly pass,
//! the block, the outcome watch and today's directive, ported from the Kotlin app.
//!
//! | Kotlin | Here |
//! |---|---|
//! | `domain/adapt/AdaptationSnapshot.kt` (what the advisors read) | [`Snapshot`] and its parts, this file |
//! | `core/time/WeekMath.kt`, `BlockPlanner.weekIdOf` | the calendar helpers, this file |
//! | `domain/adapt/DeloadAdvisor.kt` | [`fatigue`] |
//! | `domain/coach/AutoCoachPlanner.kt` | [`planner`] |
//! | `domain/coach/WeeklyReview.kt` | [`review`] |
//! | `domain/coach/OutcomeWatcher.kt`, `CoachGenBias.from` (its volume part) | [`watch`] |
//! | `domain/coach/BlockPlanner.kt` | [`block`] |
//! | `domain/coach/LifeEvents.kt` (sick, sore, injury, verdicts), `WeightPhase.kt` | [`life`] |
//! | `domain/adapt/ReadinessAdvisor.kt`, `engine/ConditioningLoad.interferencePenalty` | [`readiness`] |
//! | `domain/coach/TodayDirective.compute` | [`directive`] |
//! | (new) one mode on the owner's gear | [`gearpass`] |
//!
//! Everything here is pure: no store, no clock (now and the time zone are inputs). Kotlin's
//! `ZoneId` is a [`jiff::tz::TimeZone`]; calendar days are counted in it as Kotlin counts them.
//! Parity with the Kotlin is held by `week/parity.rs`.

pub mod block;
pub mod directive;
pub mod fatigue;
pub mod gearpass;
pub mod life;
pub mod planner;
pub mod readiness;
pub mod review;
pub mod watch;

use crate::library::{ExerciseUnit, MuscleGroup};
use crate::progression::{self as p, Bout, WeightUnit};
use jiff::civil::Date;
use jiff::tz::TimeZone;
use jiff::Timestamp;
use std::collections::{BTreeMap, BTreeSet};

pub const DAY_MS: i64 = 24 * 60 * 60 * 1000;
pub const HOUR_MS: i64 = 60 * 60 * 1000;

/// Kotlin `Session`, the fields the coach reads.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct SessionSnap {
    pub started_at: i64,
    pub finished_at: Option<i64>,
    pub total_volume_lb: Option<f64>,
    /// `normal`, `deload`, `test`, `technique`, `first_back`.
    pub session_type: String,
    pub deload_marked_here: bool,
    pub is_untracked: bool,
    /// The program day trained (`session.day_key`); empty when unknown (Kotlin's snapshot had
    /// none). Readiness compares a session's pounds with its own kind of day.
    pub day_key: String,
}

/// Kotlin `CardioEntry`, the fields the coach reads. Avex RS's rest-day flags (`rest_day`) arrive
/// here as rest entries with their reason, as Kotlin's rest days were cardio rows.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct CardioSnap {
    pub date: i64,
    /// `CardioType.code`; `rest` is a rest day.
    pub kind: String,
    pub duration_min: i32,
    pub effort: Option<String>,
    /// `sick` or `sore` on a rest day.
    pub rest_reason: Option<String>,
    pub hr_zone: Option<String>,
}

/// Kotlin `MoodEntry`. Avex RS has no mood at the finish (RS_SPEC 9): empty there.
#[derive(Debug, Clone, PartialEq)]
pub struct MoodSnap { pub recorded_at: i64, pub mood: String }

/// Kotlin `BodyweightEntry`.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct WeighIn { pub recorded_at: i64, pub weight_lb: f64 }

/// Kotlin `CheckinEntry`.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct CheckinSnap {
    pub sleep_quality: Option<i32>,
    pub soreness: Option<i32>,
    pub stress: Option<i32>,
    pub motivation: Option<i32>,
    pub sick: bool,
    /// Muscle codes, comma separated.
    pub sore_muscles: String,
    pub skipped: bool,
    pub recorded_at: i64,
}

impl CheckinSnap {
    /// Kotlin `hasAnswers`.
    pub fn has_answers(&self) -> bool {
        !self.skipped && (self.sleep_quality.is_some() || self.soreness.is_some() || self.stress.is_some()
            || self.motivation.is_some() || self.sick || !self.sore_muscles.is_empty())
    }
}

/// Kotlin `InjuryRestriction`: `scope` is `muscle` or `exercise`.
#[derive(Debug, Clone, PartialEq)]
pub struct InjurySnap { pub scope: String, pub target_key: String, pub cleared_at: Option<i64> }

/// Kotlin `HealthSnap`: Health Connect, which Avex RS reads from plan stage 9. Until then every
/// list is empty and the drivers that read them do not fire.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct HealthSnap {
    /// (ended at, minutes)
    pub sleep_nights: Vec<(i64, i32)>,
    /// (at, bpm)
    pub resting_hr: Vec<(i64, i32)>,
    /// (at, RMSSD ms)
    pub hrv: Vec<(i64, f64)>,
    /// (local midnight, steps)
    pub daily_steps: Vec<(i64, i32)>,
}

/// Kotlin `ProgramSlotSnap`.
#[derive(Debug, Clone, PartialEq)]
pub struct SlotSnap {
    pub exercise_id: String,
    pub name: String,
    pub muscle: MuscleGroup,
    pub unit: ExerciseUnit,
    pub target_sets: i32,
    pub reps_text: String,
    pub swap_candidate_ids: Vec<String>,
}

/// Kotlin `ProgramDaySnap`.
#[derive(Debug, Clone, PartialEq)]
pub struct DaySnap { pub day_key: String, pub name: String, pub slots: Vec<SlotSnap> }

/// Kotlin `AdaptationSnapshot`, with `PrefsSnap`'s fields the coach reads folded in.
#[derive(Debug, Clone)]
pub struct Snapshot {
    pub now_ms: i64,
    pub tz: TimeZone,
    pub program: Vec<DaySnap>,
    /// Finished, tracked sessions, oldest first.
    pub sessions: Vec<SessionSnap>,
    /// Bouts by the slot's exercise id, oldest first. A `BTreeMap`, so every walk over it is in one
    /// order (the parity harness hands Kotlin a sorted map).
    pub history: BTreeMap<String, Vec<Bout>>,
    /// Newest first, as Kotlin's.
    pub moods: Vec<MoodSnap>,
    pub cardio: Vec<CardioSnap>,
    pub bodyweight: Vec<WeighIn>,
    pub health: HealthSnap,
    pub plate_lb: f64,
    pub max_db_lb: Option<f64>,
    pub last_deload_applied_ms: Option<i64>,
    pub weight_unit: WeightUnit,
    /// `BodyParts.held`: muscles held light or skipped on purpose.
    pub held_muscles: BTreeSet<MuscleGroup>,
}

impl Snapshot {
    pub fn new(now_ms: i64, tz: TimeZone) -> Snapshot {
        Snapshot {
            now_ms, tz, program: Vec::new(), sessions: Vec::new(), history: BTreeMap::new(), moods: Vec::new(),
            cardio: Vec::new(), bodyweight: Vec::new(), health: HealthSnap::default(), plate_lb: 15.0, max_db_lb: None,
            last_deload_applied_ms: None, weight_unit: WeightUnit::Lb, held_muscles: BTreeSet::new(),
        }
    }

    /// Kotlin `WeightPhase.of(bodyweight) == CUT`, which `ProgressionAdvisor.evaluate` reads.
    pub fn cutting(&self) -> bool { life::WeightPhase::of(&self.bodyweight) == life::WeightPhase::Cut }

    /// What [`p::evaluate`] reads. Its calendar is a fixed offset: the zone's offset now.
    pub fn progression(&self) -> p::Snapshot {
        p::Snapshot {
            program: self.program.iter().map(|d| p::DaySnap {
                day_key: d.day_key.clone(),
                slots: d.slots.iter().map(|s| p::SlotSnap {
                    exercise_id: s.exercise_id.clone(), name: s.name.clone(), unit: s.unit, reps_text: s.reps_text.clone(),
                    swap_candidate_ids: s.swap_candidate_ids.clone(),
                }).collect(),
            }).collect(),
            session_starts: self.sessions.iter().map(|s| s.started_at).collect(),
            history: self.history.iter().map(|(k, v)| (k.clone(), v.clone())).collect(),
            plate_lb: self.plate_lb,
            max_db_lb: self.max_db_lb,
            weight_unit: self.weight_unit,
            zone_offset_ms: offset_ms(&self.tz, self.now_ms),
            cutting: self.cutting(),
        }
    }

    /// Kotlin `ProgressionAdvisor.evaluate(s, t, phase)`.
    pub fn ladder(&self, t: &p::AdaptThresholds, phase: Option<p::BlockPhase>) -> Vec<p::Recommendation> {
        p::evaluate(&self.progression(), t, phase)
    }
}

// ── The calendar ─────────────────────────────────────────────────────────────

/// The zone's offset from UTC at `ms`.
pub fn offset_ms(tz: &TimeZone, ms: i64) -> i64 {
    tz.to_offset(ts(ms)).seconds() as i64 * 1000
}

pub(crate) fn ts(ms: i64) -> Timestamp {
    Timestamp::from_millisecond(ms).unwrap_or(if ms < 0 { Timestamp::MIN } else { Timestamp::MAX })
}

/// The local date of `ms` (Kotlin `Instant.ofEpochMilli(ms).atZone(zone).toLocalDate()`).
pub fn date_of(ms: i64, tz: &TimeZone) -> Date { ts(ms).to_zoned(tz.clone()).date() }

/// Local midnight of `date` (`date.atStartOfDay(zone)`).
pub fn start_of_day_ms(date: Date, tz: &TimeZone) -> i64 {
    date.to_zoned(tz.clone()).map_or(0, |z| z.timestamp().as_millisecond())
}

/// Whole days from `a` to `b` (`ChronoUnit.DAYS.between`).
pub fn days_between_dates(a: Date, b: Date) -> i64 {
    // Days since a fixed epoch, so the subtraction never fails.
    epoch_day(b) - epoch_day(a)
}

/// Kotlin `LocalDate.toEpochDay`.
pub fn epoch_day(d: Date) -> i64 {
    let (y, m, day) = (d.year() as i64, d.month() as i64, d.day() as i64);
    // Howard Hinnant's days_from_civil.
    let y = if m <= 2 { y - 1 } else { y };
    let era = y.div_euclid(400);
    let yoe = y - era * 400;
    let mp = (m + 9) % 12;
    let doy = (153 * mp + 2) / 5 + day - 1;
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    era * 146_097 + doe - 719_468
}

/// The date of an epoch day.
pub fn date_of_epoch_day(n: i64) -> Date {
    let z = n + 719_468;
    let era = z.div_euclid(146_097);
    let doe = z - era * 146_097;
    let yoe = (doe - doe / 1460 + doe / 36_524 - doe / 146_096) / 365;
    let y = yoe + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = doy - (153 * mp + 2) / 5 + 1;
    let m = if mp < 10 { mp + 3 } else { mp - 9 };
    Date::new((if m <= 2 { y + 1 } else { y }) as i16, m as i8, d as i8).unwrap_or(Date::MIN)
}

pub fn plus_days(d: Date, n: i64) -> Date { date_of_epoch_day(epoch_day(d) + n) }

/// Calendar days between two instants in the zone.
pub fn calendar_days(from_ms: i64, to_ms: i64, tz: &TimeZone) -> i64 {
    days_between_dates(date_of(from_ms, tz), date_of(to_ms, tz))
}

/// The Monday on or before `d` (`with(DayOfWeek.MONDAY)`).
pub fn monday_of(d: Date) -> Date { plus_days(d, -(d.weekday().to_monday_zero_offset() as i64)) }

/// Kotlin `mondayStartMs`: this week's Monday at local midnight.
pub fn monday_start_ms(now_ms: i64, tz: &TimeZone) -> i64 { start_of_day_ms(monday_of(date_of(now_ms, tz)), tz) }

/// Kotlin `deloadWeekEndMs`: a deload applied Monday to Thursday runs to next Monday, one applied
/// later in the week runs through the next week too.
pub fn deload_week_end_ms(applied_ms: i64, tz: &TimeZone) -> i64 {
    let applied = date_of(applied_ms, tz);
    let monday = monday_of(applied);
    let days_left = days_between_dates(applied, plus_days(monday, 7));
    let weeks = if days_left >= 4 { 1 } else { 2 };
    start_of_day_ms(plus_days(monday, 7 * weeks), tz)
}

/// Kotlin `BlockPlanner.weekIdOf`: "2026-W27", the ISO week.
pub fn week_id_of(d: Date) -> String {
    let w = d.iso_week_date();
    format!("{}-W{:02}", w.year(), w.week())
}

/// The week id of the instant `ms` in the zone.
pub fn week_id_at(ms: i64, tz: &TimeZone) -> String { week_id_of(date_of(ms, tz)) }

/// Kotlin `BlockPlanner.weekStart`: the Monday of a week id ("2026-W27"), `None` when it is not
/// one. Kotlin's formula (Jan 4's Monday plus weeks), so week 53 of a 52-week year lands in the next.
pub fn week_start(week_id: &str) -> Option<Date> {
    let b = week_id.as_bytes();
    if b.len() != 8 || b[4] != b'-' || b[5] != b'W' || !b[..4].iter().chain(&b[6..]).all(u8::is_ascii_digit) { return None; }
    let year: i16 = week_id[..4].parse().ok()?;
    let week: i64 = week_id[6..].parse().ok()?;
    let jan4 = Date::new(year, 1, 4).ok()?;
    Some(plus_days(monday_of(jan4), 7 * (week - 1)))
}

/// Kotlin `Math.round` / `roundToInt` on a double: half up.
pub(crate) fn round_half_up(x: f64) -> i64 { (x + 0.5).floor() as i64 }

/// Java `String.format(Locale.US, "%.1f", v)`: one decimal, half up on the shortest decimal.
pub(crate) fn fmt1(v: f64) -> String {
    let t = p::trim(v);
    if t.contains('.') { t } else { format!("{t}.0") }
}

/// Kotlin's `List<Double>.average()`: the sum in order over the count.
pub(crate) fn average(xs: impl IntoIterator<Item = f64>) -> f64 {
    let (mut sum, mut n) = (0.0, 0usize);
    for x in xs { sum += x; n += 1; }
    if n == 0 { f64::NAN } else { sum / n as f64 }
}

#[cfg(test)]
mod tests;
#[cfg(test)]
mod parity;

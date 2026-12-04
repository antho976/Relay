//! Kotlin `domain/coach/TodayDirective.compute`: one answer to "what do I do today", with its reason.
//! Life first (sick, a layoff), the cold start, done for today, low readiness after yesterday, the
//! weekly budget, then the schedule.
//!
//! Then [`with_week`] (Kotlin `TodayDirective.withWeek`, stage 5) lays the week's cardio over the
//! answer: a day off the bar becomes its planned session, a lifting day picks up its finisher.
//! Freestyle is gone with the plan builder (RS_SPEC 9), so `freestyle` is always false here.

use super::life::LifeState;
use super::readiness::LESSON_READINESS;
use super::{calendar_days, date_of, plus_days, Snapshot};
use crate::cardio::plan::{Prescription, Structure};
use crate::library::MuscleGroup;
use crate::progression::{gap_phrase, AdaptThresholds, ReadinessScale};
use std::collections::BTreeSet;

/// Kotlin `LESSON_HOW_THE_COACH_WORKS`.
pub const LESSON_HOW_THE_COACH_WORKS: &str = "fundamentals.how_the_coach_works";

/// Kotlin `TodayDirective.Kind`.
#[derive(Debug, Clone, Copy, PartialEq, Eq, serde::Serialize, serde::Deserialize)]
pub enum Kind { Train, Rest, Cardio, Learn }

/// Kotlin `TodayDirective.Directive`.
#[derive(Debug, Clone, PartialEq)]
pub struct Directive {
    pub kind: Kind,
    pub headline: String,
    pub reason: String,
    pub day_key: Option<String>,
    pub secondary: Option<String>,
    pub sore_muscles: BTreeSet<MuscleGroup>,
    pub lesson_id: Option<String>,
    pub rest_from_lifting: bool,
    pub routine: bool,
    pub lifting_done: bool,
    /// The cardio the week plan asks for today: the day's session when `kind` is Cardio, an easy
    /// finisher after the lifting when it is Train ([`with_week`]). `None` when none is planned.
    pub cardio: Option<Prescription>,
}

impl Directive {
    fn new(kind: Kind, headline: impl Into<String>, reason: impl Into<String>, sore: &BTreeSet<MuscleGroup>) -> Directive {
        Directive { kind, headline: headline.into(), reason: reason.into(), day_key: None, secondary: None, sore_muscles: sore.clone(),
            lesson_id: None, rest_from_lifting: false, routine: false, lifting_done: false, cardio: None }
    }
}

/// What [`compute`] reads besides the snapshot.
#[derive(Clone)]
pub struct DirectiveInputs<'a> {
    pub readiness: Option<&'a ReadinessScale>,
    pub life: &'a LifeState,
    /// What the schedule says today is (weekday mode: today's day key, `None` on a rest weekday).
    pub next_up_day_key: Option<&'a str>,
    pub day_name: &'a dyn Fn(&str) -> String,
    pub trained_today: bool,
    pub weekday_mode: bool,
    pub sessions_this_week: usize,
    pub weekly_target: Option<usize>,
    /// The next scheduled day when today is a rest weekday, and how many days away.
    pub upcoming_day_key: Option<&'a str>,
    pub upcoming_in_days: i64,
}

/// Kotlin `TodayDirective.compute` (freestyle false).
pub fn compute(s: &Snapshot, i: &DirectiveInputs, t: &AdaptThresholds) -> Directive {
    let life = i.life;
    let sore = &life.sore_muscles;
    if life.sick {
        return Directive::new(Kind::Rest, "Rest today", "You flagged being unwell. Training through it costs more than it buys.", sore);
    }
    let finished: Vec<_> = s.sessions.iter().filter(|x| x.finished_at.is_some() && !x.is_untracked).collect();
    if finished.len() < t.readiness_min_sessions && !i.trained_today {
        let next = i.next_up_day_key;
        return Directive {
            day_key: next.map(str::to_string), lesson_id: Some(LESSON_HOW_THE_COACH_WORKS.into()),
            ..Directive::new(if next.is_some() { Kind::Train } else { Kind::Learn },
                next.map_or_else(|| "Start with the basics".to_string(), |k| (i.day_name)(k)),
                if next.is_some() { "Your first sessions set the baseline everything else is measured against." }
                else { "Nothing logged yet. Learn the movements first; the numbers come after." }, &BTreeSet::new())
        };
    }
    if i.trained_today {
        return Directive { lifting_done: true, ..Directive::new(Kind::Rest, "Done for today", "You've trained. Eat, sleep, and let it land.", sore) };
    }
    if let Some(l) = life.layoff.as_ref().filter(|l| l.away || l.returning) {
        let eased = super::round_half_up((1.0 - (1.0 + i.readiness.map_or(0, |r| r.percent) as f64 / 100.0) * life.load_scale()) * 100.0).max(0);
        let gap = gap_phrase(l.days);
        return Directive {
            day_key: i.next_up_day_key.map(str::to_string),
            ..Directive::new(Kind::Train, i.next_up_day_key.map_or_else(|| "Ease back in".to_string(), |k| (i.day_name)(k)),
                if l.away { format!("It's been {gap}. Loads start {eased}% under: this one is about showing up.") }
                else { format!("First week back after {gap} off, so loads hold {eased}% under.") }, sore)
        };
    }
    let days_since = finished.iter().map(|x| x.started_at).max().map_or(i64::from(i32::MAX), |l| calendar_days(l, s.now_ms, &s.tz));
    let low = i.readiness.map_or(0, |r| r.percent) <= -t.readiness_rest_threshold;
    if days_since <= 1 && low {
        return Directive {
            secondary: Some("A 20-minute walk would serve recovery better than a session.".into()), lesson_id: Some(LESSON_READINESS.into()),
            ..Directive::new(Kind::Cardio, "Take it easy today",
                i.readiness.map_or_else(|| "Readiness is low today.".to_string(), |r| format!("Readiness is low: {}.", r.reason)), sore)
        };
    }
    if i.weekly_target.is_some_and(|w| i.sessions_this_week >= w) && days_since <= 1 {
        return Directive { rest_from_lifting: true, ..Directive::new(Kind::Rest, "Rest today",
            format!("You've hit {} sessions this week, which is what you set out to do.", i.sessions_this_week), sore) };
    }
    let Some(next) = i.next_up_day_key else {
        let upcoming = i.upcoming_day_key.filter(|_| i.upcoming_in_days > 0);
        return Directive {
            secondary: upcoming.map(|u| format!("{} is next, {}.", (i.day_name)(u), in_days(s, i.upcoming_in_days))),
            rest_from_lifting: true,
            ..Directive::new(Kind::Rest, "Rest today", if upcoming.is_some() { "Today is a rest day in your schedule." } else { "Nothing scheduled today." }, sore)
        };
    };
    let on_deck: BTreeSet<MuscleGroup> = s.program.iter().find(|d| d.day_key == next).map(|d| d.slots.iter().map(|x| x.muscle).collect()).unwrap_or_default();
    let sore_on_deck: Vec<MuscleGroup> = sore.intersection(&on_deck).copied().collect();
    let mut reason = if days_since >= 3 { format!("It's been {days_since} days since your last session.") }
        else if i.weekday_mode { "It's what today's schedule calls for.".into() } else { "It's the next day in your rotation.".into() };
    if !sore_on_deck.is_empty() {
        reason.push_str(&format!(" You flagged {} as sore, so those come in lighter.",
            sore_on_deck.iter().map(|m| m.display_name().to_lowercase()).collect::<Vec<_>>().join(" and ")));
    }
    if i.readiness.is_some_and(|r| r.percent > 0) { reason.push_str(" Readiness is good."); }
    Directive { day_key: Some(next.into()), routine: true, ..Directive::new(Kind::Train, (i.day_name)(next), reason, sore) }
}

/// Kotlin `inDays`: "tomorrow", or "on Thursday".
fn in_days(s: &Snapshot, days: i64) -> String {
    if days == 1 { return "tomorrow".into(); }
    let d = plus_days(date_of(s.now_ms, &s.tz), days);
    let name = match d.weekday() {
        jiff::civil::Weekday::Monday => "Monday", jiff::civil::Weekday::Tuesday => "Tuesday", jiff::civil::Weekday::Wednesday => "Wednesday",
        jiff::civil::Weekday::Thursday => "Thursday", jiff::civil::Weekday::Friday => "Friday", jiff::civil::Weekday::Saturday => "Saturday",
        jiff::civil::Weekday::Sunday => "Sunday",
    };
    format!("on {name}")
}

/// Kotlin `trainedToday`.
pub fn trained_today(s: &Snapshot) -> bool {
    let start = super::start_of_day_ms(date_of(s.now_ms, &s.tz), &s.tz);
    s.sessions.iter().any(|x| x.finished_at.is_some() && !x.is_untracked && x.started_at >= start)
}

/// Kotlin `sessionsSince`.
pub fn sessions_since(s: &Snapshot, week_start_ms: i64) -> usize {
    s.sessions.iter().filter(|x| x.finished_at.is_some() && !x.is_untracked && x.started_at >= week_start_ms).count()
}

/// Kotlin `TodayDirective.DayByDay`: what sequence mode knows about today.
#[derive(Debug, Clone, PartialEq)]
pub struct DayByDay {
    pub lifted_yesterday: bool,
    pub week_has_room: bool,
    pub cardio: Option<Prescription>,
    pub next_day_name: Option<String>,
}

/// Kotlin `TodayDirective.withWeek`: the week plan laid over the lifting answer, so the day is still
/// one answer. Rest for illness, low readiness, a comeback and the cold start pass through.
pub fn with_week(base: Directive, planned: Option<&Prescription>, planned_is_session: bool, day_by_day: Option<&DayByDay>) -> Directive {
    if let Some(p) = planned {
        if base.kind == Kind::Rest && base.rest_from_lifting && planned_is_session { return cardio_day(&base, p); }
        if base.lifting_done && !planned_is_session { return cardio_day(&base, p); }
        if base.kind == Kind::Train && !planned_is_session {
            let secondary = base.secondary.clone().unwrap_or_else(|| format!("Then {} min easy cardio.", p.minutes));
            return Directive { cardio: Some(p.clone()), secondary: Some(secondary), ..base };
        }
    }
    let Some(d) = day_by_day else { return base };
    if base.kind == Kind::Rest && base.rest_from_lifting { if let Some(c) = &d.cardio { return cardio_day(&base, c); } }
    if base.kind == Kind::Train && base.routine && d.lifted_yesterday && d.week_has_room {
        if let Some(c) = &d.cardio { return cardio_day(&base, c); }
        return Directive {
            secondary: d.next_day_name.as_ref().map(|n| format!("{n} is next.")), rest_from_lifting: true,
            ..Directive::new(Kind::Rest, "Rest today", "You lifted yesterday and the week has room for a day off.", &base.sore_muscles)
        };
    }
    base
}

fn cardio_day(base: &Directive, p: &Prescription) -> Directive {
    Directive { secondary: Some(cardio_detail(p)), lesson_id: p.lesson_id.clone(), cardio: Some(p.clone()),
        ..Directive::new(Kind::Cardio, cardio_headline(p), p.reason.clone(), &base.sore_muscles) }
}

/// Kotlin `cardioHeadline`: "35 min easy", or "Intervals".
pub fn cardio_headline(p: &Prescription) -> String {
    if p.structure == Structure::Intervals { "Intervals".into() } else { format!("{} min {}", p.minutes, p.effort_word) }
}

/// Kotlin `cardioDetail`: the bpm band when zones are known, the plain cue when not, the whole
/// recipe for intervals.
pub fn cardio_detail(p: &Prescription) -> String {
    if p.structure == Structure::Intervals {
        format!("{} x 1 min hard, 1 min easy between · {} min warm-up · {} min cool-down", p.intervals, p.warm_up_minutes, p.cool_down_minutes)
    } else {
        p.zone_band.map_or_else(|| "A pace you could hold a conversation at".to_string(), |(lo, hi)| format!("Zone {} · {lo} to {hi} bpm", p.zone))
    }
}

//! Stage 9: the daily training reminder, decided here and only scheduled by the Java shell
//! (`Reminders.java`, an inexact alarm re-armed after a reboot). Kotlin's `TrainingReminder` and
//! `TrainingReminderWorker` are the model: off by default, at the chosen hour (18 by default), only
//! on a planned training day not yet trained (a workout open counts as trained: the owner is
//! already there), never on a holiday, never inside quiet hours, the text naming the day's workout
//! and a real break. RS_SPEC 8 differs from Kotlin in one place, kept here: a rest day is silent
//! (Kotlin posted a "Rest day" note), and Kotlin's streak wording is left out with the streak.
//!
//! Because the alarm fires with the app closed, the decision is made ahead: [`plan`] lists the
//! reminders of the next [`DAYS_AHEAD`] days, the shell keeps the list and arms the first; each one
//! that fires arms the next. Every change the app sees (a workout started or finished, a setting,
//! the app coming to the front) hands the shell a new list.

use crate::progression::{gap_phrase, LAYOFF_MIN_DAYS};
use crate::week::{epoch_day, plus_days, start_of_day_ms, HOUR_MS};
use jiff::civil::Date;
use jiff::tz::TimeZone;

/// The Kotlin app's keys, which the import keeps (`KEPT_SETTINGS`).
pub const ENABLED_KEY: &str = "training_reminder_enabled";
pub const HOUR_KEY: &str = "training_reminder_hour";
pub const QUIET_KEY: &str = "quiet_hours_enabled";
pub const QUIET_START_KEY: &str = "quiet_hours_start";
pub const QUIET_END_KEY: &str = "quiet_hours_end";
/// Kotlin's defaults: off, 6 PM, quiet hours off at 22 to 7.
pub const DEFAULT_HOUR: u8 = 18;
pub const DEFAULT_QUIET: (u8, u8) = (22, 7);
/// How many days ahead the shell holds reminders for.
pub const DAYS_AHEAD: i64 = 7;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Prefs {
    pub enabled: bool,
    /// 0 to 23, local.
    pub hour: u8,
    /// Quiet from `start` to `end` (crossing midnight when start > end; start == end is none).
    pub quiet: Option<(u8, u8)>,
}

impl Default for Prefs {
    fn default() -> Prefs {
        Prefs { enabled: false, hour: DEFAULT_HOUR, quiet: None }
    }
}

impl Prefs {
    /// From the settings' values as stored (`None`: unset).
    pub fn read(enabled: Option<&str>, hour: Option<&str>, quiet: Option<&str>, start: Option<&str>, end: Option<&str>) -> Prefs {
        let h = |v: Option<&str>, d: u8| v.and_then(|v| v.trim().parse::<u8>().ok()).filter(|h| *h < 24).unwrap_or(d);
        Prefs {
            enabled: enabled == Some("true"),
            hour: h(hour, DEFAULT_HOUR),
            quiet: (quiet == Some("true")).then(|| (h(start, DEFAULT_QUIET.0), h(end, DEFAULT_QUIET.1))),
        }
    }

    /// Kotlin's `QuietWindow`: is `hour` inside quiet hours?
    pub fn quiet_at(&self, hour: u8) -> bool {
        match self.quiet {
            None => false,
            Some((s, e)) if s == e => false,
            Some((s, e)) if s < e => (s..e).contains(&hour),
            Some((s, e)) => hour >= s || hour < e,
        }
    }
}

/// The week as the reminder needs it.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Week {
    /// Day keys, Monday first; empty or "rest" is a rest day (`schedule_weekly`).
    pub schedule: [String; 7],
    /// Each day key's name ("Upper A").
    pub names: Vec<(String, String)>,
    /// Dates with a workout started (finished or still open).
    pub trained: Vec<Date>,
    /// Holidays, both ends included.
    pub holidays: Vec<(Date, Date)>,
    /// The last date trained, for a break's wording.
    pub last_trained: Option<Date>,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Reminder {
    /// When it fires (wall ms).
    pub at: i64,
    pub title: String,
    pub body: String,
    pub day_key: String,
}

/// The words for a training day named `day`, `since` days after the last workout.
pub fn words(day: &str, since: Option<i64>) -> (String, String) {
    match since {
        Some(n) if n >= LAYOFF_MIN_DAYS => (format!("{day} today"), format!("First session in {}. Loads start lighter: this one is about showing up.", gap_phrase(n))),
        Some(n) if n >= 3 => ("Time to train".into(), format!("{day} today. Your last session was {n} days ago.")),
        _ => ("Time to train".into(), format!("{day} is on today.")),
    }
}

/// The reminders of the next [`DAYS_AHEAD`] days from `now`, in order; empty when off.
pub fn plan(p: &Prefs, w: &Week, now: i64, tz: &TimeZone) -> Vec<Reminder> {
    if !p.enabled || p.quiet_at(p.hour) {
        return Vec::new();
    }
    let today = crate::week::date_of(now, tz);
    let mut out = Vec::new();
    for i in 0..=DAYS_AHEAD {
        let d = plus_days(today, i);
        let at = start_of_day_ms(d, tz) + p.hour as i64 * HOUR_MS;
        if at <= now || out.len() as i64 >= DAYS_AHEAD {
            continue;
        }
        let key = &w.schedule[d.weekday().to_monday_zero_offset() as usize];
        if key.is_empty() || key == "rest" || w.trained.contains(&d) || w.holidays.iter().any(|(a, b)| *a <= d && d <= *b) {
            continue;
        }
        let name = w.names.iter().find(|(k, _)| k == key).map_or(key.as_str(), |(_, n)| n.as_str());
        let since = w.last_trained.filter(|l| *l < d).map(|l| epoch_day(d) - epoch_day(l));
        let (title, body) = words(name, since);
        out.push(Reminder { at, title, body, day_key: key.clone() });
    }
    out
}

/// The list as the shell keeps it: one reminder a line, `<at>\t<title>\t<body>`.
pub fn encode(list: &[Reminder]) -> String {
    list.iter().map(|r| format!("{}\t{}\t{}\n", r.at, r.title.replace(['\t', '\n'], " "), r.body.replace(['\t', '\n'], " "))).collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use jiff::civil::date;

    fn tz() -> TimeZone { TimeZone::UTC }
    fn at(d: Date, h: i64) -> i64 { start_of_day_ms(d, &tz()) + h * HOUR_MS }
    /// Mon Upper A, Tue Lower A, Thu Upper B, Fri Lower B.
    fn week() -> Week {
        Week {
            schedule: ["ua", "la", "", "ub", "lb", "", ""].map(String::from),
            names: [("ua", "Upper A"), ("la", "Lower A"), ("ub", "Upper B"), ("lb", "Lower B")].iter().map(|(a, b)| (a.to_string(), b.to_string())).collect(),
            ..Default::default()
        }
    }
    const MON: Date = date(2026, 11, 30);
    fn on() -> Prefs { Prefs { enabled: true, ..Default::default() } }

    #[test]
    fn off_by_default_and_off_says_nothing() {
        assert!(!Prefs::read(None, None, None, None, None).enabled);
        assert_eq!(Prefs::read(None, None, None, None, None), Prefs::default());
        assert!(plan(&Prefs::default(), &week(), at(MON, 8), &tz()).is_empty());
    }

    #[test]
    fn a_week_of_states_fires_only_on_untrained_training_days() {
        // Monday 08:00: Mon, Tue, Thu, Fri at 18:00, then next Monday (seven days ahead).
        let mut w = week();
        let l = plan(&on(), &w, at(MON, 8), &tz());
        assert_eq!(l.iter().map(|r| r.at).collect::<Vec<_>>(),
            vec![at(MON, 18), at(plus_days(MON, 1), 18), at(plus_days(MON, 3), 18), at(plus_days(MON, 4), 18), at(plus_days(MON, 7), 18)]);
        assert_eq!((l[0].title.as_str(), l[0].body.as_str(), l[0].day_key.as_str()), ("Time to train", "Upper A is on today.", "ua"));
        // Trained Monday at noon: Monday drops out.
        w.trained.push(MON);
        w.last_trained = Some(MON);
        let l = plan(&on(), &w, at(MON, 12), &tz());
        assert_eq!(l[0].at, at(plus_days(MON, 1), 18));
        // Past the hour on Tuesday: Tuesday is gone, Thursday next, its break said.
        let l = plan(&on(), &w, at(plus_days(MON, 1), 19), &tz());
        assert_eq!(l[0].at, at(plus_days(MON, 3), 18));
        assert_eq!(l[0].body, "Upper B today. Your last session was 3 days ago.");
        // Wednesday, Saturday and Sunday are rest days: never.
        for r in &l {
            let wd = crate::week::date_of(r.at, &tz()).weekday().to_monday_zero_offset();
            assert!(![2, 5, 6].contains(&wd), "{r:?}");
        }
    }

    #[test]
    fn a_holiday_and_an_open_workout_hold_it_and_a_layoff_is_named() {
        let mut w = week();
        w.holidays.push((MON, plus_days(MON, 2)));
        let l = plan(&on(), &w, at(MON, 8), &tz());
        assert_eq!(l[0].at, at(plus_days(MON, 3), 18));
        let mut w = week();
        w.trained.push(MON); // a workout open now
        assert_eq!(plan(&on(), &w, at(MON, 9), &tz())[0].at, at(plus_days(MON, 1), 18));
        let mut w = week();
        w.last_trained = Some(plus_days(MON, -20));
        let l = plan(&on(), &w, at(MON, 8), &tz());
        assert_eq!(l[0].title, "Upper A today");
        assert_eq!(l[0].body, "First session in 20 days. Loads start lighter: this one is about showing up.");
    }

    #[test]
    fn quiet_hours_hold_the_reminder_and_cross_midnight() {
        let p = Prefs { enabled: true, hour: 22, quiet: Some((21, 7)) };
        assert!(plan(&p, &week(), at(MON, 8), &tz()).is_empty());
        assert!(p.quiet_at(23) && p.quiet_at(3) && !p.quiet_at(7) && !p.quiet_at(18));
        let p = Prefs { enabled: true, hour: 18, quiet: Some((22, 7)) };
        assert_eq!(plan(&p, &week(), at(MON, 8), &tz()).len(), 5);
        assert!(!Prefs { quiet: Some((9, 9)), ..p }.quiet_at(9));
        assert_eq!(Prefs::read(Some("true"), Some("7"), Some("true"), Some("23"), Some("6")), Prefs { enabled: true, hour: 7, quiet: Some((23, 6)) });
        assert_eq!(Prefs::read(Some("true"), Some("99"), Some("false"), None, None).hour, DEFAULT_HOUR);
    }

    #[test]
    fn the_shells_list_is_one_line_each() {
        let l = plan(&on(), &week(), at(MON, 8), &tz());
        let e = encode(&l);
        assert_eq!(e.lines().count(), l.len());
        assert_eq!(e.lines().next().unwrap(), format!("{}\tTime to train\tUpper A is on today.", at(MON, 18)));
    }
}

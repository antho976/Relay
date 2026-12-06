//! What the pages say, worked out from what the store holds (RS_SPEC.md 1.4 and 3.1). Pure: the
//! worker reads a [`Snapshot`] from the store and calls [`state`], and the UI thread only draws
//! what comes back. No clock here: "today" and the time zone are passed in.

use jiff::civil::Date;
use jiff::tz::TimeZone;
use relay_gym::avex::{
    ActiveWorkout, DayView, Program, ProgramDay, RecentSession, SameDay, SessionRow,
};
use relay_gym::gear::Gear;
use relay_gym::program::{GeneratedDay, GeneratedExercise};
use relay_gym::rest::RestTimer;

/// The setting the chosen weekdays live in: the Kotlin app's key and format (`WeeklySchedule`),
/// seven comma-joined day keys, Monday first, an empty entry a rest day.
pub const SCHEDULE_KEY: &str = "schedule_weekly";
/// The Kotlin app's `schedule_mode` beside it: "weekday" when the schedule is followed.
pub const MODE_KEY: &str = "schedule_mode";

/// Everything the pages read, as the worker took it from the store.
/// Whether `d` falls in one of the holidays set (first and last day included).
pub fn away(breaks: &[(Date, Date)], d: Date) -> bool {
    breaks.iter().any(|(a, b)| *a <= d && d <= *b)
}

/// The last day of the time away that `d` falls in, holidays that touch or overlap joined into
/// one ("Nov 28 to Dec 3" and "Dec 4 to Dec 10" are away until Dec 10). None when `d` is not away.
pub fn away_until(breaks: &[(Date, Date)], d: Date) -> Option<Date> {
    let mut to = breaks.iter().filter(|(a, b)| *a <= d && d <= *b).map(|(_, b)| *b).max()?;
    while let Some(b) = breaks.iter().filter(|(a, b)| to.tomorrow().is_ok_and(|n| *a <= n) && *b > to).map(|(_, b)| *b).max() {
        to = b;
    }
    Some(to)
}

#[derive(Clone, Debug, Default)]
pub struct Snapshot {
    /// Every holiday set, past ones included: their days are never missed training.
    pub breaks: Vec<(Date, Date)>,
    pub program: Option<Program>,
    /// `schedule_weekly`, parsed; `None` when the store has none.
    pub schedule: Option<[String; 7]>,
    pub active: Option<ActiveWorkout>,
    /// This week's finished workouts (Monday to Sunday, `week`), oldest first, untracked left out.
    pub week: Vec<SessionRow>,
    /// The newest finished workouts (`recent_sessions`), newest first, untracked left out.
    pub recent: Vec<RecentSession>,
    /// The last finished workout against the one before it of the same day (`last_vs_same_day`).
    pub same_day: Option<SameDay>,
    /// Volumes of the last workouts of that same day, oldest first, up to seven (the trend).
    pub trend: Vec<f64>,
    pub gear: Gear,
    /// The open workout as the workout page draws it (made by the worker, `store::workout`).
    pub workout: Option<Workout>,
    /// When the notifications feed was last opened (ms, the `feed_seen` setting): what the coach
    /// did after it counts on Train's bell.
    pub feed_seen: Option<i64>,
    /// The body parts left out of the plan (Settings ▸ Training ▸ Leave out).
    pub skips: relay_gym::avex::Skips,
    /// What each past workout's day was called (`Avex::day_names_of`), for the days the plan no
    /// longer has.
    pub names: std::collections::HashMap<String, String>,
    /// The coach's reads (`store::coach_data`); `None` where only the narrow reads were taken.
    pub coach: Option<Box<CoachData>>,
    /// Cardio's reads (`store::cardio_data`, stage 5).
    pub cardio: Option<Box<CardioData>>,
    /// The Academy's reads (stage 6): the lesson ledger, the last workouts, the week's sets.
    pub academy: Option<Box<relay_gym::avex::AcademyReads>>,
    /// Weigh-ins of the last 120 days, oldest first (Train's body-weight reading).
    pub weights: Vec<(jiff::civil::Date, f64)>,
    /// The working sets per muscle of each workout in `recent`, by its id, busiest first: the
    /// small figure of a Recent row.
    pub recent_muscles: std::collections::HashMap<i64, Vec<(relay_gym::library::MuscleGroup, u32)>>,
    /// What Train's two readings show (the `train_readings` setting).
    pub shown: [Shown; 2],
    /// The volume lifted in each of the last seven weeks, oldest first, this week last.
    pub week_volumes: Vec<f64>,
    /// Health Connect's last seven dates against the seven before (the sleep, heart and step
    /// readings).
    pub watch: relay_gym::health::WatchWeek,
}

/// The setting Train's two readings are kept in: two codes, "last,weight" ([`Shown::pair`]). This
/// phone's own, as its look is.
pub const SHOWN_KEY: &str = "train_readings";

/// What one of Train's two readings shows. The owner picks each (2026-12-04: "last workout +
/// bodyweight can be changed for other metrics"): a tap on a reading lists these.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum Shown {
    #[default]
    LastWorkout,
    Week,
    BodyWeight,
    Cardio,
    Sleep,
    RestingHr,
    Hrv,
    Steps,
}

impl Shown {
    pub const ALL: [Shown; 8] = [Shown::LastWorkout, Shown::Week, Shown::BodyWeight, Shown::Cardio, Shown::Sleep, Shown::RestingHr, Shown::Hrv, Shown::Steps];
    pub const DEFAULT: [Shown; 2] = [Shown::LastWorkout, Shown::BodyWeight];

    pub fn code(self) -> &'static str {
        match self {
            Shown::LastWorkout => "last",
            Shown::Week => "week",
            Shown::BodyWeight => "weight",
            Shown::Cardio => "cardio",
            Shown::Sleep => "sleep",
            Shown::RestingHr => "resting",
            Shown::Hrv => "hrv",
            Shown::Steps => "steps",
        }
    }

    /// The reading's label, and its name in the list.
    pub fn name(self) -> &'static str {
        match self {
            Shown::LastWorkout => "Last workout",
            Shown::Week => "This week",
            Shown::BodyWeight => "Body weight",
            Shown::Cardio => "Cardio",
            Shown::Sleep => "Sleep",
            Shown::RestingHr => "Resting heart rate",
            Shown::Hrv => "HRV",
            Shown::Steps => "Steps",
        }
    }

    /// What it measures, for the list's second line.
    pub fn what(self) -> &'static str {
        match self {
            Shown::LastWorkout => "Pounds lifted, against the one before",
            Shown::Week => "Pounds lifted this week, by week",
            Shown::BodyWeight => "Seven-day average and its trend",
            Shown::Cardio => "Minutes this week, against your goal",
            Shown::Sleep => "A night, the last seven",
            Shown::RestingHr => "The last seven days",
            Shown::Hrv => "The last seven nights",
            Shown::Steps => "A day, the last seven",
        }
    }

    /// The two kept in the setting; anything unreadable, or the same one twice, is the default.
    pub fn pair(setting: Option<&str>) -> [Shown; 2] {
        let of = |c: &str| Shown::ALL.into_iter().find(|s| s.code() == c.trim());
        match setting.and_then(|s| s.split_once(',')).map(|(a, b)| (of(a), of(b))) {
            Some((Some(a), Some(b))) if a != b => [a, b],
            _ => Shown::DEFAULT,
        }
    }

    /// The pair as drawn: never the same one twice.
    pub fn settled(p: [Shown; 2]) -> [Shown; 2] {
        if p[0] == p[1] { Shown::DEFAULT } else { p }
    }

    pub fn encode(p: [Shown; 2]) -> String {
        format!("{},{}", p[0].code(), p[1].code())
    }

    /// `slot` showing `pick`: the other slot takes what this one held when it showed `pick`
    /// already, so the two never show the same thing.
    pub fn picked(mut p: [Shown; 2], slot: usize, pick: Shown) -> [Shown; 2] {
        let (slot, other) = (slot.min(1), 1 - slot.min(1));
        if p[other] == pick {
            p[other] = p[slot];
        }
        p[slot] = pick;
        p
    }
}

/// What the Cardio tab and Train's cardio read (stage 5), as the worker took it from the store at
/// `now`. Worded by `cardio.rs`.
#[derive(Clone, Debug, PartialEq)]
pub struct CardioData {
    pub now: i64,
    pub today: Date,
    pub week: relay_gym::avex::CardioWeek,
    /// The Progress lens, one per type with a paced session, most-logged first.
    pub progress: Vec<relay_gym::avex::CardioProgress>,
    /// The latest sessions, newest first, rest days left out (Train's Recent).
    pub recent: Vec<relay_gym::cardio::CardioEntry>,
    /// The types logged lately, newest first (the log sheet's first chips).
    pub recent_types: Vec<String>,
    /// Minutes a week, every type, the last 12 weeks, the newest (this one) last.
    pub weekly_minutes: Vec<i32>,
}

/// What the coach's pages read, as the worker took it from the store at `now` (RS_STORE.md, "As
/// built: stage 3 pass"). Worded by `coach.rs`.
#[derive(Clone, Debug, PartialEq)]
pub struct CoachData {
    pub now: i64,
    /// Today's answer (`Avex::today`).
    pub today: relay_gym::avex::Today,
    /// This week's pass, once it has run.
    pub week: Option<relay_gym::avex::WeekReport>,
    /// The record's first page: up to [`RECORD_PAGE`] weeks, newest first (`coach_record`).
    pub record: Vec<relay_gym::avex::WeekReport>,
    pub block: Option<relay_gym::avex::BlockState>,
    pub fatigue: relay_gym::avex::FatigueReading,
    /// The standing gear advice (live), unless "Not now" keeps it quiet.
    pub advice: Option<relay_gym::coach::GearAdvice>,
    /// The pass's open advice change ("Bought them" / "Not now" settle it).
    pub advice_change: Option<i64>,
    /// Until when "Not now" keeps the advice quiet.
    pub quiet_until: Option<i64>,
    /// Today's check-in, when one was logged.
    pub checkin: Option<relay_gym::avex::CheckinInput>,
    /// Today's weigh-in.
    pub weight: Option<f64>,
    /// The gear the Gear page lists.
    pub gear: Gear,
    /// The lifts hidden from swaps, each id with its name, by name: Gear's "Hidden" list.
    pub hidden: Vec<(String, String)>,
    /// Changes a finished workout has trained since they were applied (the row shows the days
    /// left, not Undo).
    pub tried: Vec<i64>,
    /// The training reminders of the next week, as the shell keeps them (`reminder::encode`;
    /// empty when the reminder is off).
    pub reminders: String,
}

/// Weeks of the record read at a time.
pub const RECORD_PAGE: usize = 12;

/// What the UI draws, all of it already worded.
#[derive(Clone, Debug, PartialEq)]
pub enum State {
    /// No program yet: the first-run page.
    Setup(Setup),
    Ready {
        train: Box<Train>,
        workout: Option<Box<Workout>>,
    },
}

#[derive(Clone, Debug, PartialEq)]
pub struct Setup {
    /// The owner's gear, as lines: (what, the detail).
    pub gear: Vec<(String, String)>,
}

/// One day's mark in This week.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Mark {
    /// Lifted that day: a filled accent dot.
    Trained,
    /// Today, a training day not done yet: an accent ring.
    Today,
    /// A lifting day still to come: a quiet ring.
    Planned,
    /// A lifting day gone by with no workout: a dim ring.
    Missed,
    /// A day of a holiday set, nothing done: the sun (not a miss, not owed).
    Holiday,
    /// A day with nothing set, in a week with no training days picked: a dim dot. Not a rest day,
    /// since no day was planned to rest from.
    Unset,
    /// A rest day: the moon.
    Rest,
    /// Today, a rest day: the moon in ink.
    RestToday,
    /// Cardio done that day (no lifting): the pulse in the accent.
    Cardio,
    /// A cardio day the coach planned, still to come (or today's): the pulse, quiet (in ink today).
    CardioPlanned,
    CardioToday,
}

/// What the page's one key does.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Key {
    /// Start this program day (filled key).
    Start(String),
    /// Train another day on a rest day (outlined key).
    Anyway(String),
    /// Back into the open workout (filled key).
    Resume,
    /// Today's answer is the planned cardio: the log sheet, filled in from the plan (filled key).
    Cardio,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Reading {
    pub label: &'static str,
    /// `None`: nothing to show yet; the figure's line says so in words.
    pub value: Option<String>,
    pub unit: &'static str,
    pub note: String,
    /// Oldest first; fewer than two draws no line.
    pub trend: Vec<f32>,
    /// The least change the line's full height stands for.
    pub span: f32,
    /// The trend is drawn as bars from zero, the newest in the accent (the last workouts'
    /// volumes), not as a line.
    pub bars: bool,
    /// The figure set a record: the PR tag beside it.
    pub pr: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Recent {
    /// "MON".
    pub weekday: String,
    /// "30".
    pub day: String,
    pub name: String,
    pub note: String,
    pub pr: bool,
    /// The workout's id (a tap opens its page), or the cardio session's (a tap opens its sheet).
    pub session: i64,
    /// The row is a cardio session.
    pub cardio: bool,
    /// When it was done (ms): Recent is newest first across both.
    pub at: i64,
    /// The day as the row's second line leads with it: "Today", "Yesterday", "Fri 4 Dec".
    pub when: String,
    /// The working sets per muscle, busiest first (empty on a cardio row): the row's figure.
    pub muscles: Vec<(relay_gym::library::MuscleGroup, u32)>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Train {
    pub date: String,
    pub title: String,
    /// The answer's reason in full, as the watch is sent it.
    pub reason: String,
    /// What of the reason the page says under the title ([`why`]): only what changes the day (unwell,
    /// easing back, low readiness, a sore muscle, a deload). Empty on an ordinary day, whose plan
    /// line says enough.
    pub why: String,
    pub plan: String,
    pub key: Key,
    pub key_words: &'static str,
    /// The plan day the title opens (`plan.rs`): the one the key names, the open workout's, or
    /// on a cardio day the next lifting day. Empty with none.
    pub plan_day: String,
    /// "2 of 4".
    pub week_count: String,
    /// Said once under the week when no training days are picked ([`NO_WEEK`]); `None` otherwise.
    pub week_note: Option<String>,
    /// Monday first.
    pub week: [(&'static str, Mark); 7],
    pub today: usize,
    /// What the coach read (`None`: not read). Train no longer lists it: the notifications feed
    /// does (`notify.rs`), and the bell counts what is new in it.
    pub coach: Option<Box<CoachData>>,
    /// When the feed was last opened (ms).
    pub feed_seen: Option<i64>,
    pub readings: [Reading; 2],
    /// What each of them shows (the list's tick).
    pub shown: [Shown; 2],
    /// Newest first, at most three.
    pub recent: Vec<Recent>,
    /// Cardio's reads, for the Cardio tab and the log sheet.
    pub cardio: Option<Box<CardioData>>,
    /// The Academy's reads.
    pub academy: Option<Box<relay_gym::avex::AcademyReads>>,
    /// What the watch's idle screen, tiles and complications are sent (`/glance/today`): this
    /// page's answer, the day it names, the week's count and volume, the readiness adjustment.
    pub glance: relay_gym::watch::GlanceInputs,
}

/// When the card asks "How many more could you have done?" (the Kotlin `effort_prompt` setting).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Prompt {
    /// After a lift's last planned set (the default, "last").
    LastSet,
    /// After every working set ("every").
    EverySet,
    /// Never ("off").
    Off,
}

impl Prompt {
    pub fn from_code(c: Option<&str>) -> Prompt {
        match c {
            Some("every") => Prompt::EverySet,
            Some("off") => Prompt::Off,
            _ => Prompt::LastSet,
        }
    }
}

/// The open workout, as the store holds it, for the workout page (`workout.rs`).
#[derive(Clone, Debug, PartialEq)]
pub struct Workout {
    pub session: i64,
    pub started_at: i64,
    pub name: String,
    /// The day with every slot's targets, last time and today's sets (`day_with_targets`).
    pub day: Box<DayView>,
    /// The rest saved in the draft.
    pub timer: Option<RestTimer>,
    /// Why the rest is as long as it is (`rest_for_next_set`'s reason), for the controls.
    pub rest_reason: String,
    /// The lift the rest follows: the last set logged.
    pub rest_exercise: Option<String>,
    /// Each slot's next rest in seconds, as `rest_for_next_set` prices it now.
    pub next_rest: Vec<u32>,
    /// By lift: the heaviest working set at each rep count over everything logged, today's sets
    /// included (`Avex::pr_frontier`), for "PR at 9 reps" under the weight. A lift never logged
    /// before today has no entry.
    pub pr_bests: Box<std::collections::HashMap<String, Vec<(i32, f64)>>>,
    pub prompt: Prompt,
    pub gear: Gear,
    /// The warm-up page shows: warm-up not turned off, "Start lifting" not pressed, nothing logged.
    pub warmup_open: bool,
    /// The session note.
    pub journal: String,
    /// The swap sheet's candidates for each slot (`swap_options`), by slot key.
    pub swap_options:
        Box<std::collections::HashMap<String, Vec<&'static relay_gym::library::ExerciseDef>>>,
    /// Each lift's finished sessions for its chart sheet (`lift_history`, newest first, eight at
    /// most), each with its date as the sheet prints it ("Nov 28"), by library id.
    pub history: Box<std::collections::HashMap<String, Vec<(relay_gym::avex::LiftPoint, String)>>>,
    /// Kotlin's `swapDislikePromptEnabled` (the `swap_dislike_prompt` setting, on unless "0").
    pub dislike_prompt: bool,
    /// Kotlin's `restTimerAlertEnabled` (`rest_timer_alert_enabled`, on unless "false"): the buzz
    /// and the "Rest done" notification at the rest's end.
    pub rest_alert: bool,
    /// The comparison line's word on an eased day (Kotlin's `easingBackNote`): "EASING BACK IN ·
    /// FIRST WEEK BACK…" after a layoff, or the deload week's; `None` on an ordinary day.
    pub easing: Option<String>,
    /// The watch's part in the rest's end (filled by the worker, `watch::Side`).
    pub handoff: crate::shell::Handoff,
}

/// "Nov 28": a chart row's date.
pub fn short_date(ms: i64, tz: &TimeZone) -> String {
    let d = date_of(ms, tz);
    format!("{} {}", MONTHS[d.month() as usize - 1], d.day())
}

pub const LETTERS: [&str; 7] = ["M", "T", "W", "T", "F", "S", "S"];
/// Under Train's week when the store has no training days (a backup whose week could not be read
/// from its history, a schedule cleared).
/// Under the week while a body part is left out for some days: why a day rests or a workout is
/// shorter, and when that ends. (A part left out for good is the plan itself and needs no word.)
pub fn week_out_note(s: &relay_gym::avex::Skips, tz: &TimeZone) -> Option<String> {
    let parts = part_names(&s.week_parts());
    let back = date_of(s.week_until?, tz);
    if parts.is_empty() {
        return None;
    }
    let one = s.week_parts().len() == 1 && s.week_parts()[0] == relay_gym::avex::SkipPart::Core;
    Some(format!("{parts} {} left out until {} {} {}.", if one { "is" } else { "are" }, SHORT[weekday(back)], MONTHS[back.month() as usize - 1], back.day()))
}

/// "Legs", "Legs and arms", "Legs, arms and core": the first with its capital.
pub fn part_names(parts: &[relay_gym::avex::SkipPart]) -> String {
    let names: Vec<String> = parts.iter().enumerate().map(|(i, p)| if i == 0 { p.name().to_string() } else { p.name().to_lowercase() }).collect();
    match names.as_slice() {
        [] => String::new(),
        [a] => a.clone(),
        [head @ .., last] => format!("{} and {last}", head.join(", ")),
    }
}

pub const NO_WEEK: &str = "No training days are set. Pick your days in Settings.";

pub const SHORT: [&str; 7] = ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"];
pub const MONTHS: [&str; 12] = [
    "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
];

pub const COACH_ZERO: &str = "The coach reads your week each time the app opens.";

/// Monday 0 .. Sunday 6.
pub fn weekday(d: Date) -> usize {
    d.weekday().to_monday_zero_offset() as usize
}

/// The local date of an epoch-ms instant.
pub fn date_of(ms: i64, tz: &TimeZone) -> Date {
    jiff::Timestamp::from_millisecond(ms)
        .map(|t| t.to_zoned(tz.clone()).date())
        .unwrap_or_default()
}

/// Kotlin's `WeeklySchedule.parse`.
pub fn parse_schedule(s: &str) -> [String; 7] {
    let parts: Vec<&str> = if s.is_empty() {
        Vec::new()
    } else {
        s.split(',').collect()
    };
    std::array::from_fn(|i| parts.get(i).map_or(String::new(), |p| p.trim().to_string()))
}

/// Kotlin's `WeeklySchedule.fromWeekdays`: the program's days in order land on the chosen
/// weekdays in calendar order; extra weekdays stay rest.
pub fn schedule_from(days: &[bool; 7], keys: &[String]) -> [String; 7] {
    let mut out: [String; 7] = Default::default();
    for (wd, key) in (0..7).filter(|i| days[*i]).zip(keys) {
        out[wd] = key.clone();
    }
    out
}

pub fn encode_schedule(s: &[String; 7]) -> String {
    s.join(",")
}

/// "1,234".
pub fn thousands(v: f64) -> String {
    let n = v.round().max(0.0) as u64;
    let s = n.to_string();
    let mut out = String::new();
    for (i, c) in s.chars().enumerate() {
        if i > 0 && (s.len() - i).is_multiple_of(3) {
            out.push(',');
        }
        out.push(c);
    }
    out
}

fn day_named<'a>(p: Option<&'a Program>, key: &str) -> Option<&'a ProgramDay> {
    p.and_then(|p| p.days.iter().find(|d| d.day_key == key))
}

/// A day key's name: the program's, or the key made readable ("upper-b" → "Upper b").
fn name_of(p: Option<&Program>, names: &std::collections::HashMap<String, String>, key: &str) -> String {
    if let Some(d) = day_named(p, key) {
        return d.name.clone();
    }
    // A day the plan no longer has (rebuilt since, or left out this week): what it was called.
    if let Some(n) = names.get(key) {
        return n.clone();
    }
    if key.is_empty() {
        return "Workout".into();
    }
    let s = key.replace(['-', '_'], " ");
    let mut c = s.chars();
    c.next()
        .map(|f| f.to_uppercase().chain(c).collect())
        .unwrap_or_default()
}

/// "6 exercises · 17 sets · about 50 min" for a program day.
pub fn plan_line(d: &ProgramDay) -> String {
    let gd = GeneratedDay {
        key: d.day_key.clone(),
        name: d.name.clone(),
        word: d.word.clone(),
        accent_hex: d.accent_hex.clone(),
        archetype: d.archetype.clone(),
        exercises: d
            .slots
            .iter()
            .map(|s| GeneratedExercise {
                lib_id: s.exercise_id.clone(),
                sets: s.sets,
                reps: s.reps.clone(),
            })
            .collect(),
    };
    let plan = &relay_gym::program::to_day_plans(&[gd])[0];
    let min = relay_gym::session::estimate_minutes(plan, relay_gym::session::default_rest_seconds);
    let sets: u32 = d.slots.iter().map(|s| s.sets).sum();
    let n = d.slots.len();
    format!(
        "{n} exercise{} · {sets} sets · about {min} min",
        if n == 1 { "" } else { "s" }
    )
}

fn minutes_of(d: &ProgramDay) -> String {
    plan_line(d)
        .rsplit(" · ")
        .next()
        .unwrap_or_default()
        .to_string()
}

/// How a past date reads from today: "yesterday", "on Mon", "12 days ago".
fn ago(day: Date, today: Date) -> String {
    let n = (today - day).get_days();
    match n {
        0 => "today".into(),
        1 => "yesterday".into(),
        2..=6 => format!("on {}", SHORT[weekday(day)]),
        _ => format!("{n} days ago"),
    }
}

/// The day to train next when the store has no weekly schedule (an import without one): the
/// Kotlin app's sequence mode, the day after the last one finished, cycling.
fn next_in_sequence(s: &Snapshot) -> Option<String> {
    let p = s.program.as_ref()?;
    let last = s
        .recent
        .iter()
        .find_map(|x| p.days.iter().position(|d| d.day_key == x.session.day_key));
    let i = last.map_or(0, |i| (i + 1) % p.days.len().max(1));
    p.days.get(i).map(|d| d.day_key.clone())
}

/// On holiday: the first lifting day after it ends, its key and "Next: Upper A · Mon 7 Dec ·
/// about 50 min" (the date said, as it may be weeks off).
fn after_away(s: &Snapshot, p: &Program, to: Date) -> Option<(String, String)> {
    let back = to.tomorrow().ok()?;
    let (d, k) = match &s.schedule {
        Some(sch) => (0..7).find_map(|i| {
            let d = back.checked_add(jiff::Span::new().days(i)).ok()?;
            let k = &sch[weekday(d)];
            (!k.is_empty()).then(|| (d, k.clone()))
        })?,
        None => (back, next_in_sequence(s)?),
    };
    let name = name_of(Some(p), &s.names, &k);
    let min = day_named(Some(p), &k).map(minutes_of).unwrap_or_default();
    let line = format!("Next: {name} · {} {} {} · {min}", SHORT[weekday(d)], d.day(), MONTHS[d.month() as usize - 1]);
    Some((k, line))
}

/// On a day off: the next lifting day's key and "Next: Upper B · Thu · about 50 min".
fn rest_next(s: &Snapshot, p: &Program, wd: usize) -> (String, String) {
    let next = match &s.schedule {
        Some(sch) => (1..=7).find_map(|i| {
            let k = &sch[(wd + i) % 7];
            (!k.is_empty()).then(|| (i, k.clone()))
        }),
        None => next_in_sequence(s).map(|k| (1, k)),
    };
    match next {
        Some((i, k)) => {
            let name = name_of(Some(p), &s.names, &k);
            let min = day_named(Some(p), &k).map(minutes_of).unwrap_or_default();
            let line = format!("Next: {name} · {} · {min}", SHORT[(wd + i) % 7]);
            (k, line)
        }
        None => (
            p.days.first().map(|d| d.day_key.clone()).unwrap_or_default(),
            String::new(),
        ),
    }
}

/// Everything the UI draws.
pub fn state(s: &Snapshot, today: Date, tz: &TimeZone) -> State {
    let Some(program) = &s.program else {
        return State::Setup(Setup {
            gear: gear_lines(&s.gear),
        });
    };
    let workout = s.workout.clone().map(Box::new);
    State::Ready {
        train: Box::new(train(s, program, today, tz)),
        workout,
    }
}

fn train(s: &Snapshot, p: &Program, today: Date, tz: &TimeZone) -> Train {
    let wd = weekday(today);
    let dated: Vec<(Date, &SessionRow)> = s
        .week
        .iter()
        .map(|x| (date_of(x.started_at, tz), x))
        .collect();
    let trained_on = |d: Date| dated.iter().any(|(x, _)| *x == d);
    let last = s
        .recent
        .first()
        .map(|r| (date_of(r.session.started_at, tz), &r.session));
    let date = format!(
        "Today · {} {} {}",
        SHORT[wd],
        today.day(),
        MONTHS[today.month() as usize - 1]
    );

    // Today's answer is the week's.
    let slot = match &s.schedule {
        Some(sch) => Some(sch[wd].clone()).filter(|k| !k.is_empty()),
        None => next_in_sequence(s),
    };
    let done_today = trained_on(today);
    let (title, reason, plan, key, key_words);
    // What the page says of the reason; the branches that have something worth a line set it.
    let mut said = String::new();
    // A holiday set over today: nothing is owed; the day's workout stays one tap away.
    let away_to = away_until(&s.breaks, today);
    if let (None, Some(to), false) = (&s.active, away_to, done_today) {
        title = "On holiday".into();
        let back = if to == today { "today".to_string() } else { format!("until {} {} {}", SHORT[weekday(to)], to.day(), MONTHS[to.month() as usize - 1]) };
        reason = format!("You're away {back}. Nothing is owed while you are, and the coach waits.");
        said = format!("You're away {back}.");
        let (k, line) = match slot.clone() {
            Some(k) => {
                let line = day_named(Some(p), &k).map(plan_line).unwrap_or_default();
                (k, line)
            }
            // A day off: the next lifting day is the first one after the time away, not one
            // inside it.
            None => after_away(s, p, to).unwrap_or_else(|| rest_next(s, p, wd)),
        };
        plan = line;
        key = Key::Anyway(k);
        key_words = "Train anyway";
    } else if let Some(a) = &s.active {
        let name = name_of(Some(p), &s.names, &a.session.day_key);
        let at =
            jiff::Timestamp::from_millisecond(a.session.started_at).map(|t| t.to_zoned(tz.clone()));
        reason = match at {
            Ok(z) if z.date() == today => {
                format!("You started it at {:02}:{:02}.", z.hour(), z.minute())
            }
            Ok(z) => format!("You started it {}.", ago(z.date(), today)),
            Err(_) => "It is still open.".into(),
        };
        said = reason.clone();
        plan = day_named(Some(p), &a.session.day_key)
            .map(plan_line)
            .unwrap_or_default();
        title = name;
        key = Key::Resume;
        key_words = "Resume";
    } else if let Some(c) = s.coach.as_deref() {
        // The coach's answer (`Avex::today`): its headline and reason, the deload's line after it.
        use relay_gym::week::directive::Kind;
        let d = &c.today.directive;
        title = d.headline.clone();
        let mut why = d.reason.clone();
        // A cardio day's second line is how hard (a zone, or the talk test): it goes on the plan's
        // line under the reason, not into it.
        if let Some(sec) = d.secondary.as_ref().filter(|_| d.kind != relay_gym::week::directive::Kind::Cardio || d.cardio.is_none()) {
            why = format!("{why} {sec}");
        }
        if let Some(n) = &c.today.deload_note {
            why = format!("{why} {n}");
        }
        reason = why;
        said = said_of(d, c.today.deload_note.as_deref());
        match (&d.kind, &d.day_key) {
            (Kind::Cardio, _) if d.cardio.is_some() => {
                // The planned cardio (stage 5): logged from the sheet, filled in from the plan.
                let p = d.cardio.as_ref().map(|p| p.total_minutes()).unwrap_or_default();
                plan = match &d.secondary {
                    Some(sec) => format!("{sec} · about {p} min"),
                    None => format!("About {p} min"),
                };
                key = Key::Cardio;
                key_words = "Log cardio";
            }
            (Kind::Train, Some(k)) => {
                plan = day_named(Some(p), k).map(plan_line).unwrap_or_default();
                key = Key::Start(k.to_string());
                key_words = "Start workout";
            }
            _ => {
                let (k, line) = rest_next(s, p, wd);
                plan = line;
                key = Key::Anyway(k);
                key_words = "Train anyway";
            }
        }
    } else if let Some(k) = slot.filter(|_| !done_today) {
        title = name_of(Some(p), &s.names, &k);
        reason = match last {
            Some((d, x)) => format!("{} was {}.", name_of(Some(p), &s.names, &x.day_key), ago(d, today)),
            None => "Your first workout on this plan.".into(),
        };
        plan = day_named(Some(p), &k).map(plan_line).unwrap_or_default();
        key = Key::Start(k);
        key_words = "Start workout";
    } else {
        // Rest: what is next.
        let next = match &s.schedule {
            Some(sch) => (1..=7).find_map(|i| {
                let k = &sch[(wd + i) % 7];
                (!k.is_empty()).then(|| (i, k.clone()))
            }),
            None => next_in_sequence(s).map(|k| (1, k)),
        };
        title = "Rest today".into();
        let done = if done_today {
            let n = dated.iter().filter(|(d, _)| *d == today).count();
            if n == 1 {
                format!(
                    "You trained {} today. ",
                    name_of(
                        Some(p),
                        &s.names,
                        &dated
                            .last()
                            .map(|x| x.1.day_key.clone())
                            .unwrap_or_default()
                    )
                )
            } else {
                format!("You trained {n} times today. ")
            }
        } else {
            String::new()
        };
        match next {
            Some((i, k)) => {
                let name = name_of(Some(p), &s.names, &k);
                let when = if i == 1 {
                    "tomorrow".to_string()
                } else {
                    format!("on {}", SHORT[(wd + i) % 7])
                };
                reason = format!("{done}{name} is {when}.");
                let min = day_named(Some(p), &k).map(minutes_of).unwrap_or_default();
                plan = format!("Next: {name} · {} · {min}", SHORT[(wd + i) % 7]);
                key = Key::Anyway(k);
            }
            None => {
                said = "No lifting day is on your week.".into();
                reason = format!("{done}No lifting day is on your week.");
                plan = String::new();
                key = Key::Anyway(
                    p.days
                        .first()
                        .map(|d| d.day_key.clone())
                        .unwrap_or_default(),
                );
            }
        }
        key_words = "Train anyway";
    }

    // This week, Monday first.
    let monday = today
        .checked_sub(jiff::Span::new().days(wd as i64))
        .unwrap_or(today);
    let mut trained = 0;
    let mut planned = 0;
    // Cardio's days: done (active, no lifting that day), and the coach's cardio days still owed.
    let cardio_on = |d: Date| {
        s.cardio.as_deref().is_some_and(|c| c.week.entries.iter().any(|e| e.kind != "rest" && date_of(e.date, tz) == d))
    };
    let cardio_planned = |i: usize| {
        s.cardio.as_deref().is_some_and(|c| {
            c.week.planned.iter().any(|p| {
                p.weekday == i && !p.finisher && p.state != relay_gym::avex::PlannedState::Done
            })
        })
    };
    let week = std::array::from_fn(|i| {
        let d = monday
            .checked_add(jiff::Span::new().days(i as i64))
            .unwrap_or(today);
        let lifting = match &s.schedule {
            Some(sch) => !sch[i].is_empty(),
            None => false,
        };
        let off = away(&s.breaks, d);
        // A lifting day away is off the count, unless you trained it anyway ("2 of 0" otherwise).
        planned += (lifting && (!off || trained_on(d))) as usize;
        let mark = if trained_on(d) {
            trained += 1;
            Mark::Trained
        } else if off && !cardio_on(d) {
            Mark::Holiday
        } else if i == wd {
            if matches!(key, Key::Start(_) | Key::Resume) {
                Mark::Today
            } else if cardio_on(d) {
                Mark::Cardio
            } else if key == Key::Cardio || cardio_planned(i) {
                Mark::CardioToday
            } else if s.schedule.is_none() {
                Mark::Unset
            } else {
                Mark::RestToday
            }
        } else if cardio_on(d) {
            Mark::Cardio
        } else if !lifting && i > wd && cardio_planned(i) {
            Mark::CardioPlanned
        } else if s.schedule.is_none() {
            Mark::Unset
        } else if !lifting {
            Mark::Rest
        } else if i < wd {
            Mark::Missed
        } else {
            Mark::Planned
        };
        (LETTERS[i], mark)
    });
    let planned = if s.schedule.is_some() {
        planned
    } else {
        p.days.len()
    };

    let glance = relay_gym::watch::GlanceInputs {
        headline: Some(title.clone()),
        reason: Some(reason.clone()),
        next_day: match &key {
            Key::Start(k) | Key::Anyway(k) => (!k.is_empty()).then(|| name_of(Some(p), &s.names, k)),
            Key::Resume => Some(title.clone()),
            Key::Cardio => None,
        },
        adjustment: s.coach.as_deref().and_then(|c| c.today.readiness.as_ref()).map(|r| r.percent),
        done: trained as u32,
        planned: s.schedule.is_some().then_some(planned as u32),
        volume_lb: s.week.iter().map(|x| x.total_volume_lb).sum(),
    };
    let plan_day = match &key {
        Key::Start(k) | Key::Anyway(k) => k.clone(),
        Key::Resume => s.active.as_ref().map(|a| a.session.day_key.clone()).unwrap_or_default(),
        Key::Cardio => rest_next(s, p, wd).0,
    };
    Train {
        glance,
        plan_day,
        feed_seen: s.feed_seen,
        date,
        title,
        reason,
        why: said,
        plan,
        key,
        key_words,
        week_count: format!("{trained} of {planned}"),
        week_note: if s.schedule.is_none() { Some(NO_WEEK.to_string()) } else { week_out_note(&s.skips, tz) },
        week,
        today: wd,
        coach: s.coach.clone(),
        // A snapshot made by default holds the same one twice: the default pair then.
        readings: Shown::settled(s.shown).map(|k| reading_of(s, k)),
        shown: Shown::settled(s.shown),
        cardio: s.cardio.clone(),
        academy: s.academy.clone(),
        recent: recent_rows(s, p, today, tz),
    }
}

/// What the page says of the coach's reason under the title. An ordinary day says nothing: "It's
/// what today's schedule calls for", a rest day in the schedule, the baseline line and a planned
/// cardio's pitch repeat the title or the plan line. Kept: unwell, easing back after time off, low
/// readiness, a sore muscle coming in lighter, and the deload's note, each of which changes the day.
fn said_of(d: &relay_gym::week::directive::Directive, deload: Option<&str>) -> String {
    use relay_gym::week::directive::Kind;
    let baseline = d.lesson_id.as_deref() == Some(relay_gym::week::directive::LESSON_HOW_THE_COACH_WORKS);
    let kept = if baseline || d.rest_from_lifting || d.lifting_done || (d.kind == Kind::Cardio && d.cardio.is_some()) {
        ""
    } else if d.routine {
        // Only the sore muscles' sentence, when there is one.
        d.reason.find("You flagged").map_or("", |i| {
            let rest = &d.reason[i..];
            rest.find(". ").map_or(rest, |e| &rest[..=e])
        })
    } else {
        d.reason.as_str()
    };
    [kept, deload.unwrap_or_default()].iter().filter(|x| !x.is_empty()).copied().collect::<Vec<_>>().join(" ")
}

/// Recent (RS_SPEC 3.1, item 7): the last three workouts and cardio sessions, newest first.
fn recent_rows(s: &Snapshot, p: &Program, today: Date, tz: &TimeZone) -> Vec<Recent> {
    // "Today", "Yesterday", then the day itself: the row's second line leads with it.
    let when = |d: Date| match (today - d).get_days() {
        0 => "Today".to_string(),
        1 => "Yesterday".to_string(),
        _ => format!("{} {} {}", SHORT[weekday(d)], d.day(), MONTHS[d.month() as usize - 1]),
    };
    let mut rows: Vec<Recent> = s
            .recent
            .iter()
            .take(3)
            .map(|r| {
                let x = &r.session;
                let d = date_of(x.started_at, tz);
                let min = if x.active_seconds > 0 {
                    x.active_seconds / 60
                } else {
                    x.finished_at.map_or(0, |f| (f - x.started_at) / 60_000)
                };
                let lifts = r.lifts;
                Recent {
                    weekday: SHORT[weekday(d)].to_uppercase(),
                    day: d.day().to_string(),
                    name: name_of(Some(p), &s.names, &x.day_key),
                    note: format!(
                        "{min} min · {lifts} lift{} · {} sets",
                        if lifts == 1 { "" } else { "s" },
                        r.sets
                    ),
                    pr: r.has_record,
                    session: x.id,
                    cardio: false,
                    at: x.started_at,
                    when: when(d),
                    muscles: s.recent_muscles.get(&x.id).cloned().unwrap_or_default(),
                }
            })
            .collect();
    for e in s.cardio.iter().flat_map(|c| c.recent.iter()).take(3) {
        let d = date_of(e.date, tz);
        rows.push(Recent {
            weekday: SHORT[weekday(d)].to_uppercase(),
            day: d.day().to_string(),
            name: crate::cardio::type_name(&e.kind),
            note: crate::cardio::session_line(e),
            pr: false,
            session: e.id,
            cardio: true,
            at: e.date,
            when: when(d),
            muscles: Vec::new(),
        });
    }
    rows.sort_by_key(|r| std::cmp::Reverse(r.at));
    rows.truncate(3);
    rows
}

/// Whether the last finished workout set a record (the PR tag beside its volume).
fn last_set_a_record(s: &Snapshot) -> bool {
    let Some(last) = s.same_day.as_ref().map(|d| d.last.id) else { return false };
    s.recent.iter().any(|r| r.session.id == last && r.has_record)
}

/// One of Train's readings, as the owner picked it.
pub fn reading_of(s: &Snapshot, k: Shown) -> Reading {
    let w = &s.watch;
    match k {
        Shown::LastWorkout => last_workout(s.same_day.as_ref(), &s.trend, last_set_a_record(s)),
        Shown::BodyWeight => body_weight(&s.weights),
        Shown::Week => week_volume(&s.week_volumes, s.week.len()),
        Shown::Cardio => cardio_minutes(s.cardio.as_deref()),
        Shown::Sleep => watch_reading(k, w.sleep.map(|(m, c)| (hours(m), c.map(|c| (c, format!("{} min", c.abs().round() as i64))))), "h"),
        Shown::RestingHr => watch_reading(k, w.resting_hr.map(|(b, c)| (format!("{}", b.round() as i64), c.map(|c| (c, format!("{} bpm", c.abs().round() as i64))))), "bpm"),
        Shown::Hrv => watch_reading(k, w.hrv.map(|(v, c)| (format!("{}", v.round() as i64), c.map(|c| (c, format!("{}%", c.abs().round() as i64))))), "ms"),
        Shown::Steps => watch_reading(k, w.steps.map(|(v, c)| (thousands(v), c.map(|c| (c, thousands(c.abs()))))), "a day"),
    }
}

/// Minutes as hours and minutes: "7:12".
fn hours(min: f64) -> String {
    let m = min.round().max(0.0) as i64;
    format!("{}:{:02}", m / 60, m % 60)
}

/// The pounds lifted this week against last week's, with the last seven weeks as bars.
pub fn week_volume(weeks: &[f64], workouts: usize) -> Reading {
    let now = weeks.last().copied().unwrap_or(0.0);
    let before = weeks.len().checked_sub(2).map(|i| weeks[i]).filter(|v| *v > 0.0);
    let any = weeks.iter().any(|v| *v > 0.0);
    let note = match (workouts, before) {
        (_, Some(b)) => format!("Last week {} lb", thousands(b)),
        (0, None) if any => "Nothing lifted last week".to_string(),
        (0, None) => "No workout finished yet".to_string(),
        (n, None) => format!("{n} workout{} so far", if n == 1 { "" } else { "s" }),
    };
    let trend: Vec<f32> = weeks.iter().map(|v| *v as f32).collect();
    Reading {
        label: Shown::Week.name(),
        value: any.then(|| thousands(now)),
        unit: "lb",
        note,
        trend: if any && trend.len() >= 2 { trend } else { Vec::new() },
        span: 1.0,
        bars: true,
        pr: false,
    }
}

/// This week's cardio minutes against the goal, with the last seven weeks as bars.
pub fn cardio_minutes(c: Option<&CardioData>) -> Reading {
    let Some(c) = c else {
        return Reading { label: Shown::Cardio.name(), value: None, unit: "min", note: "No cardio logged yet".into(), trend: Vec::new(), span: 1.0, bars: true, pr: false };
    };
    let any = c.weekly_minutes.iter().any(|m| *m > 0);
    let trend: Vec<f32> = c.weekly_minutes.iter().rev().take(7).rev().map(|m| *m as f32).collect();
    Reading {
        label: Shown::Cardio.name(),
        value: Some(c.week.aggregate.minutes.to_string()),
        unit: "min",
        note: format!("Of {} min this week", c.week.target),
        trend: if any && trend.len() >= 2 { trend } else { Vec::new() },
        span: 1.0,
        bars: true,
        pr: false,
    }
}

/// A Health Connect reading: its seven-day average and how it moved from the seven before
/// (`(change, its size in words)`). No reading says so; these have no line to draw.
fn watch_reading(k: Shown, v: Option<(String, Option<(f64, String)>)>, unit: &'static str) -> Reading {
    let (value, note) = match v {
        None => (None, "Nothing from Health Connect yet".to_string()),
        Some((v, None)) => (Some(v), "7-day average".to_string()),
        Some((v, Some((c, size)))) => {
            let note = if size.starts_with('0') { "Level with the week before".to_string() } else { format!("{size} {} the week before", if c < 0.0 { "under" } else { "over" }) };
            (Some(v), note)
        }
    };
    Reading { label: k.name(), value, unit, note, trend: Vec::new(), span: 1.0, bars: false, pr: false }
}

/// Last workout's volume against the one before it of the same day (an upper day against the
/// last upper day), with up to seven of that day's workouts as bars, the last one in the accent.
pub fn last_workout(same: Option<&SameDay>, trend: &[f64], pr: bool) -> Reading {
    let v: Vec<f64> = trend.to_vec();
    let pair = same.map(|d| {
        (
            d.last.total_volume_lb,
            d.previous.as_ref().map(|p| p.total_volume_lb),
        )
    });
    let (value, note) = match pair {
        None => (None, "No workout finished yet".to_string()),
        Some((only, None)) => (Some(thousands(only)), "Your first on record".to_string()),
        Some((last, Some(before))) => {
            let (before, last) = (&before, &last);
            let note = if *before <= 0.0 {
                "The one before moved nothing".to_string()
            } else {
                let pct = ((last - before) / before * 100.0).round() as i64;
                match pct {
                    0 => "Level with the one before".to_string(),
                    p if p > 0 => format!("{p}% over the one before"),
                    p => format!("{}% under the one before", -p),
                }
            };
            (Some(thousands(*last)), note)
        }
    };
    let trend: Vec<f32> = v.iter().rev().take(7).rev().map(|x| *x as f32).collect();
    let span = v.last().map_or(1.0, |l| (*l as f32 * 0.1).max(1.0));
    let trend = if trend.len() >= 2 { trend } else { Vec::new() };
    Reading {
        label: "Last workout",
        value,
        unit: "lb",
        note,
        trend,
        span,
        bars: true,
        pr: pr && same.is_some(),
    }
}

/// Body weight as its seven-day average and its trend (`relay_gym::stats::weight_reading`), the
/// line the averages of the last 30 days; its zero state until the first weigh-in.
pub fn body_weight(weights: &[(jiff::civil::Date, f64)]) -> Reading {
    let Some(r) = relay_gym::stats::weight_reading(weights) else {
        return Reading {
            label: "Body weight",
            value: None,
            unit: "lb",
            note: "No weigh-ins yet".into(),
            trend: Vec::new(),
            span: 2.0,
            bars: false,
            pr: false,
        };
    };
    let since = r.latest.checked_sub(jiff::Span::new().days(30)).unwrap_or(r.latest);
    let trend: Vec<f32> = r.series.iter().filter(|(d, _)| *d >= since).map(|(_, v)| *v as f32).collect();
    Reading {
        label: "Body weight",
        value: Some(format!("{:.1}", r.avg_lb)),
        unit: "lb",
        note: weight_change_words(&r),
        trend: if trend.len() >= 2 { trend } else { Vec::new() },
        span: 2.0,
        bars: false,
        pr: false,
    }
}

/// "1.3 lb down in 30 days", "Level in 30 days", "2.0 lb up since 1 Sep", "7-day average".
pub fn weight_change_words(r: &relay_gym::stats::WeightReading) -> String {
    let Some((d, since)) = r.change else { return "7-day average".into() };
    let when = match since {
        relay_gym::stats::Since::Month => "in 30 days".to_string(),
        relay_gym::stats::Since::First(f) => format!("since {} {}", f.day(), MONTHS[f.month() as usize - 1]),
    };
    if d.abs() < 0.05 {
        format!("Level {when}")
    } else {
        format!("{:.1} lb {} {when}", d.abs(), if d < 0.0 { "down" } else { "up" })
    }
}

fn gear_lines(g: &Gear) -> Vec<(String, String)> {
    let dbs = g.dumbbells();
    let db = match dbs.as_slice() {
        [] => "None".to_string(),
        [one] => format!("{} lb", relay_gym::units::trim_decimal(*one)),
        [rest @ .., last] => format!(
            "{} and {} lb",
            rest.iter()
                .map(|x| relay_gym::units::trim_decimal(*x))
                .collect::<Vec<_>>()
                .join(", "),
            relay_gym::units::trim_decimal(*last)
        ),
    };
    let plate = relay_gym::units::trim_decimal(g.plate_lb);
    let stack = match g.stack_plates {
        Some(n) => format!("{n} plates of {plate} lb"),
        None => format!("{plate} lb plates, how many not set yet"),
    };
    vec![
        ("Dumbbells".into(), format!("{db} pairs")),
        ("The stack".into(), stack),
    ]
}

/// The split a number of days gets (`splits::base`), in words for the first-run page.
pub fn split_words(days: usize) -> &'static str {
    match days {
        0 => "Pick at least one day",
        1..=3 => "Full body",
        4 => "Upper and lower",
        5 => "Push, pull, legs, upper, lower",
        6 => "Push, pull, legs, twice",
        _ => "Push, pull, legs, twice, and core",
    }
}

#[cfg(test)]
mod shown_tests {
    use super::*;

    #[test]
    fn the_two_readings_are_kept_as_two_codes_and_never_the_same_one() {
        assert_eq!(Shown::pair(None), Shown::DEFAULT);
        assert_eq!(Shown::pair(Some("week,sleep")), [Shown::Week, Shown::Sleep]);
        assert_eq!(Shown::pair(Some("week,week")), Shown::DEFAULT, "the same one twice");
        assert_eq!(Shown::pair(Some("week,nothing")), Shown::DEFAULT, "a code not known");
        for k in Shown::ALL {
            assert_eq!(Shown::pair(Some(&Shown::encode([k, Shown::ALL[(Shown::ALL.iter().position(|x| *x == k).unwrap() + 1) % 8]])))[0], k);
        }
        // Picking what the other side shows swaps the two.
        assert_eq!(Shown::picked(Shown::DEFAULT, 0, Shown::BodyWeight), [Shown::BodyWeight, Shown::LastWorkout]);
        assert_eq!(Shown::picked(Shown::DEFAULT, 1, Shown::Cardio), [Shown::LastWorkout, Shown::Cardio]);
        assert_eq!(Shown::picked(Shown::DEFAULT, 0, Shown::LastWorkout), Shown::DEFAULT);
    }

    #[test]
    fn this_week_reads_against_last_week_and_says_its_zero() {
        let r = week_volume(&[0.0; 7], 0);
        assert_eq!((r.value.as_deref(), r.note.as_str(), r.trend.len()), (None, "No workout finished yet", 0));
        let r = week_volume(&[0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 5_520.0], 1);
        assert_eq!((r.value.as_deref(), r.note.as_str()), (Some("5,520"), "1 workout so far"));
        let r = week_volume(&[0.0, 0.0, 0.0, 0.0, 0.0, 21_340.0, 12_760.0], 2);
        assert_eq!((r.value.as_deref(), r.note.as_str(), r.bars, r.trend.len()), (Some("12,760"), "Last week 21,340 lb", true, 7));
        let r = week_volume(&[0.0, 0.0, 0.0, 0.0, 0.0, 21_340.0, 0.0], 0);
        assert_eq!((r.value.as_deref(), r.note.as_str()), (Some("0"), "Last week 21,340 lb"), "an honest zero for a week not begun");
    }

    #[test]
    fn a_watch_reading_says_how_it_moved_or_that_there_is_none() {
        let r = watch_reading(Shown::Sleep, None, "h");
        assert_eq!((r.value, r.note.as_str()), (None, "Nothing from Health Connect yet"));
        let r = watch_reading(Shown::Sleep, Some((hours(453.0), Some((12.0, "12 min".into())))), "h");
        assert_eq!((r.value.as_deref(), r.note.as_str()), (Some("7:33"), "12 min over the week before"));
        let r = watch_reading(Shown::RestingHr, Some(("58".into(), Some((-2.0, "2 bpm".into())))), "bpm");
        assert_eq!(r.note, "2 bpm under the week before");
        let r = watch_reading(Shown::RestingHr, Some(("58".into(), Some((0.2, "0 bpm".into())))), "bpm");
        assert_eq!(r.note, "Level with the week before");
        let r = watch_reading(Shown::Hrv, Some(("62".into(), None)), "ms");
        assert_eq!(r.note, "7-day average");
    }
}

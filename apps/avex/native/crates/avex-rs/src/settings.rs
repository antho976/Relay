//! Settings (RS_SPEC 6; Relay design 48, "profile--settings", reworked 2026-12-04): an index of
//! categories, each its own page of rows with its live value and, at its foot, a reset of that
//! category (Undo on the snackbar; Training's asks first, since it rebuilds the program). Gear
//! opens the Gear page; Your data holds the exports, the import, a delete per kind and "Erase
//! everything". Each change is in its own small sheet or, for an on/off, on the row itself. What survives of the
//! Kotlin app's settings (RS_SPEC 9 leaves the rest out): the name; the week, session length, goal
//! and experience (a change of these rebuilds the program and asks first, naming what it replaces;
//! weekdays alone can move with the program kept); effort, rest, the rest alert, the warm-up; the
//! cardio goal, age and max heart rate; the phone's notification and exact-alarm state (Android);
//! the store's file, the export, and "Import from Avex", the later way in to the first run's
//! import, behind a confirm. Every value is checked by the store (`Avex::set_profile`); a refusal
//! comes back in its words.

use crate::draw::WIDTH;
use crate::kit::{self, Ctx};
use crate::open;
use crate::profile::ProfileData;
use crate::store::Cmd;
use crate::theme::{self as t, ty, upper};
use crate::today::{LETTERS, MONTHS, SHORT};
use crate::store::ExportKind;
use relay_gym::avex::{ClearKind, SettingEdit, SettingsGroup, SkipFor, SkipPart, Skips, EXPERIENCE, GOALS};

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;

/// The app's version, as the header prints it.
pub const VERSION: &str = env!("CARGO_PKG_VERSION");

/// The phone's own state, as the shell reads it (`None` on the desktop).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Phone {
    pub notifications: bool,
    pub exact_alarms: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub enum Sheet {
    Name,
    Week([bool; 7]),
    Length(Option<i32>),
    Goal(String, String),
    Cardio,
    Body,
    Rest(u32, u32),
    Effort,
    /// The training reminder as it is being set (saved whole).
    Reminder(relay_gym::reminder::Prefs),
    /// A holiday as it is being set: its first day and how many days.
    Holidays(jiff::civil::Date, i64),
    /// What is left out of the plan, as it is being set: each part ([`SkipPart::ALL`]'s order),
    /// and how many days "for some days" is.
    LeaveOut([SkipFor; 3], u32),
    /// The lifts hidden from swaps, each with "Show again".
    Hidden,
    /// Your data ▸ Export: the files that can be written.
    Export,
    /// Your data ▸ Delete: a kind's rows, or everything.
    Delete,
}

impl Sheet {
    /// A list whose rows act at once: no Save key under it.
    fn is_list(&self) -> bool {
        matches!(self, Sheet::Effort | Sheet::Hidden | Sheet::Export | Sheet::Delete)
    }
}

/// A category of the index: each opens its own page.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Cat {
    Training,
    Workout,
    Cardio,
    Phone,
    Server,
    Data,
}

impl Cat {
    pub fn title(self) -> &'static str {
        match self {
            Cat::Training => "Training",
            Cat::Workout => "In a workout",
            Cat::Cardio => "Cardio",
            Cat::Phone => "Phone",
            Cat::Server => "Your server",
            Cat::Data => "Your data",
        }
    }

    /// The snackbar's words after a delete.
    pub fn cleared(k: ClearKind, n: u32) -> String {
        let (name, _) = clear_words(k, n);
        format!("Deleted {} · a copy of the store was kept", name.to_lowercase())
    }

    fn mark(self) -> &'static str {
        match self {
            Cat::Training => "cat:training",
            Cat::Workout => "cat:workout",
            Cat::Cardio => "cat:cardio",
            Cat::Phone => "cat:phone",
            Cat::Server => "cat:server",
            Cat::Data => "cat:data",
        }
    }

    fn icon(self) -> &'static str {
        match self {
            Cat::Training => "dumbbell",
            Cat::Workout => "timer",
            Cat::Cardio => "pulse",
            Cat::Phone => "phone",
            Cat::Server => "swap",
            Cat::Data => "note",
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub enum Confirm {
    /// Delete every row of a kind (how many there are).
    Clear(ClearKind, u32),
    /// Erase everything.
    Erase,
    /// Rebuild the program: weekdays, goal, experience, minutes.
    Rebuild([bool; 7], String, String, Option<i32>),
    Import,
    /// Disconnect from the owner's server.
    Disconnect,
}

/// What the "Your server" section asks the app to do.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum SyncAct {
    Connect,
    SyncNow,
    Disconnect,
    /// The owner's answer to the question: keep this phone's copy.
    Keep,
    /// Take the server's.
    Take,
}

#[derive(Default, Debug)]
pub struct Local {
    pub scroll: crate::ui::Scroll,
    pub sheet: Option<Sheet>,
    pub confirm: Option<Confirm>,
    /// A typed value the sheet could not read, in words.
    pub error: Option<String>,
    /// Connected to the owner's server (the import's confirm says it replaces the server's copy).
    pub connected: bool,
    /// The category open (`None`: the index).
    pub sub: Option<Cat>,
    /// The Appearance row's summary (the app's look, set each frame).
    pub look: String,
}

#[derive(Default, Debug)]
pub struct Out {
    pub back: bool,
    pub cmds: Vec<Cmd>,
    /// Rebuild confirmed: weekdays, goal, experience, minutes (the app adds the seed).
    pub rebuild: Option<([bool; 7], String, String, Option<i32>)>,
    /// "Replace everything" confirmed: open the backup picker.
    pub import: bool,
    /// Open the phone's settings page for "notifications" or "alarms".
    pub system: Option<&'static str>,
    /// Health Connect: ask for the read permissions (true) or open its page for this app (false).
    pub health: Option<bool>,
    /// The "Your server" section.
    pub sync: Option<SyncAct>,
    /// Open the Gear page.
    pub gear: bool,
    /// Open the Appearance page.
    pub appearance: bool,
    /// A group reset: the group, what puts it back (Undo), the snackbar's words.
    pub reset: Option<(SettingsGroup, Vec<SettingEdit>, String)>,
    /// Write this export and offer it.
    pub export: Option<ExportKind>,
    /// Delete every row of a kind, confirmed (how many there were).
    pub clear: Option<(ClearKind, u32)>,
    /// "Erase everything", confirmed.
    pub erase: bool,
    /// A holiday taken away: its row, first and last day (the snackbar's Undo sets it again).
    pub holiday_removed: Option<(i64, jiff::civil::Date, jiff::civil::Date)>,
}

/// The days a part is left out for when none is yet.
pub const LEAVE_OUT_DAYS: u32 = 7;

/// Under the Leave out sheet's "Days out": the day those parts are back ("Back Sat Dec 12").
pub fn leave_out_caption(today: jiff::civil::Date, days: u32) -> String {
    let back = today.checked_add(jiff::Span::new().days(days as i64)).unwrap_or(today);
    format!("Back {}", day_words(back))
}

/// "7 days", "1 day".
fn days_words(n: u32) -> String {
    if n == 1 { "1 day".into() } else { format!("{n} days") }
}

/// What the Leave out sheet opens on: each part as it stands, and the days still to go while
/// some part is out for days (a week to start from).
pub fn leave_out_start(s: &Skips, back: Option<jiff::civil::Date>, today: jiff::civil::Date) -> ([SkipFor; 3], u32) {
    let left = back.and_then(|b| u32::try_from((b - today).get_days()).ok()).filter(|n| *n >= 1).unwrap_or(LEAVE_OUT_DAYS);
    (SkipPart::ALL.map(|p| s.of(p)), left)
}

/// What Save sends: a part whose length changes, one already out for days when the days do, and
/// one out for good again: the store makes a plan left without it before 2026-12-06 whole (the
/// week kept at its days, the lower back and the core kept) and does nothing to any other.
pub fn leave_out_cmds(s: &Skips, back: Option<jiff::civil::Date>, today: jiff::civil::Date, picked: [SkipFor; 3], days: u32) -> Vec<Cmd> {
    let left = back.map(|b| (b - today).get_days() as i64);
    SkipPart::ALL.into_iter().zip(picked)
        .filter(|(part, how)| s.of(*part) != *how || (*how == SkipFor::Week && left != Some(days as i64)) || *how == SkipFor::Always)
        .map(|(part, how)| Cmd::LeaveOut(part, how, days))
        .collect()
}

/// The height [`leave_out_body`] takes.
pub fn leave_out_h() -> f32 {
    3.0 * (ty::lab_s().lh() + 10.0 + 36.0 + 16.0) + 4.0 + 56.0
}

/// The Leave out sheet's own part, in Settings and on the plan's day page: each part with its
/// three lengths, how many days "days" is (the Rest sheet's stepper), and what the lengths do.
pub fn leave_out_body(cx: &mut Ctx, x: f32, mut y: f32, w: f32, picked: &mut [SkipFor; 3], days: &mut u32, today: jiff::civil::Date) {
    let lab = ty::lab_s();
    for (i, part) in SkipPart::ALL.into_iter().enumerate() {
        cx.c.text(&upper(part.name()), x + 8.0, y, lab);
        y += lab.lh() + 10.0;
        let mut cx_ = x;
        for (how, word, code) in [(SkipFor::No, "In the plan".to_string(), "in-the-plan"), (SkipFor::Week, days_words(*days), "days"), (SkipFor::Always, "For good".to_string(), "for-good")] {
            let (cw, hit) = chip(cx, cx_, y, &word, picked[i] == how, format!("skip:{}:{code}", part.code()));
            if hit {
                picked[i] = how;
            }
            cx_ += cw + 8.0;
        }
        y += 36.0 + 16.0;
    }
    y += 4.0;
    let fs = ty::h_s().size_to(24.0);
    // The name over the day they are back, as a Settings row reads.
    let (ns, vs) = (ty::lab_m(), ty::lab_s());
    let ty0 = y + (48.0 - ns.lh() - 4.0 - vs.lh()) / 2.0;
    cx.c.text(&upper("Days out"), x + 8.0, ty0, ns);
    cx.c.text(&upper(&leave_out_caption(today, *days)), x + 8.0, ty0 + ns.lh() + 4.0, vs);
    cx.c.text(&days.to_string(), x + w / 2.0 + 10.0, y + (48.0 - fs.lh()) / 2.0, fs.center());
    for (dx, step, word) in [(w - 108.0, -1i32, "minus"), (w - 52.0, 1, "plus")] {
        cx.c.outline(x + dx, y + 2.0, 44.0, 44.0, t::KEY_R, t::HAIR, t::outline());
        cx.c.text(if step < 0 { "−" } else { "+" }, x + dx + 22.0, y + 2.0 + (44.0 - ty::t_l().lh()) / 2.0, ty::t_l().center());
        cx.mark(format!("skip-days:{word}"), x + dx, y + 2.0, 44.0, 44.0);
        if cx.tap(x + dx, y + 2.0, 44.0, 44.0) {
            *days = (*days as i32 + step).clamp(1, relay_gym::avex::SKIP_DAYS_MAX as i32) as u32;
        }
    }
}

pub const NAME_FIELD: &str = "set-name";
pub const CARDIO_FIELD: &str = "set-cardio";
pub const AGE_FIELD: &str = "set-age";
pub const HR_FIELD: &str = "set-hr";

fn goal_word(code: &str) -> &'static str {
    GOALS.iter().find(|g| g.0 == code).map_or("Build muscle", |g| g.1)
}
fn exp_word(code: &str) -> &'static str {
    EXPERIENCE.iter().find(|g| g.0 == code).map_or("Intermediate", |g| g.1)
}

/// "2:00".
pub fn clock(s: u32) -> String {
    format!("{}:{:02}", s / 60, s % 60)
}

/// The weekdays a schedule trains on, Monday first.
pub fn days_of(s: &Option<[String; 7]>) -> [bool; 7] {
    match s {
        Some(s) => std::array::from_fn(|i| !s[i].is_empty() && s[i] != "rest"),
        None => [false; 7],
    }
}

/// "A, B and C".
pub fn and_list(v: &[String]) -> String {
    match v {
        [] => String::new(),
        [one] => one.clone(),
        [rest @ .., last] => format!("{} and {last}", rest.join(", ")),
    }
}

/// "6 PM", "12 AM".
pub fn hour_words(h: u8) -> String {
    match h {
        0 => "12 AM".into(),
        12 => "12 PM".into(),
        h if h < 12 => format!("{h} AM"),
        h => format!("{} PM", h - 12),
    }
}

/// The Reminder row's value: off, or its hour and quiet hours.
pub fn reminder_words(p: &relay_gym::reminder::Prefs) -> String {
    if !p.enabled {
        return "Off · tap to set".into();
    }
    match p.quiet {
        Some((a, b)) if a != b => format!("{} · quiet {} to {}", hour_words(p.hour), hour_words(a), hour_words(b)),
        _ => format!("{} · on training days", hour_words(p.hour)),
    }
}

/// The Health Connect row's value (stage 9): what the app may read, and what a tap does.
pub fn health_words(h: Option<&relay_gym::health::Access>) -> String {
    match h {
        None => "Not on this computer".into(),
        Some(a) if !a.available => "Needs Android 14 or later".into(),
        Some(a) if a.granted.is_empty() => "Not allowed · tap to let Avex RS read it".into(),
        Some(a) if a.granted.len() < relay_gym::health::Kind::ALL.len() => {
            format!("Reading {} of {} · tap to open Health Connect", a.granted.len(), relay_gym::health::Kind::ALL.len())
        }
        Some(_) => "Sleep, heart rate, HRV, steps, weight, workouts".into(),
    }
}

/// Each row's title and live value, in order, grouped. Pure, so the tests read the same words.
pub fn rows(d: &ProfileData, phone: Option<Phone>, health: Option<&relay_gym::health::Access>) -> Vec<(&'static str, Vec<(&'static str, String)>)> {
    let s = &d.settings;
    let days = days_of(&s.schedule);
    let week = if days.iter().any(|d| *d) {
        (0..7).filter(|i| days[*i]).map(|i| SHORT[i]).collect::<Vec<_>>().join(" · ")
    } else {
        "No weekdays set".into()
    };
    let length = s.session_minutes.map_or("Any length".to_string(), |m| format!("About {m} min"));
    let effort = match s.effort_prompt.as_str() {
        "every" => "Asked after every set",
        "off" => "Never asked",
        _ => "Asked after the last set",
    };
    let cardio = format!("{} min a week{}", s.cardio_goal.0, if s.cardio_goal.1 { "" } else { " · the default" });
    let body = match (s.age, s.max_hr) {
        (_, Some(h)) => format!("Max {h} bpm, set by hand"),
        (Some(a), None) => format!("Age {a} · max {} bpm", 208 - (7 * a) / 10),
        (None, None) => "Not set · zones read in words".to_string(),
    };
    let (notes, alarms) = match phone {
        Some(p) => (
            if p.notifications { "Allowed".to_string() } else { "Off · open the phone's settings".to_string() },
            if p.exact_alarms { "On time".to_string() } else { "Can come late · open the phone's settings".to_string() },
        ),
        None => ("Not on this computer".to_string(), "Not on this computer".to_string()),
    };
    let export = match d.export_at {
        Some(ms) => {
            let z = jiff::Timestamp::from_millisecond(ms).map(|t| t.to_zoned(jiff::tz::TimeZone::system())).ok();
            z.map_or("Written".into(), |z| format!("Written {} {} {:02}:{:02}", z.day(), MONTHS[z.month() as usize - 1], z.hour(), z.minute()))
        }
        None => "Not written yet · after your next workout".to_string(),
    };
    let import = match s.imported {
        Some((ms, n)) => {
            let d = jiff::Timestamp::from_millisecond(ms).map(|t| t.to_zoned(jiff::tz::TimeZone::system()).date()).unwrap_or_default();
            format!("Brought in {} {} · {n} workouts", d.day(), MONTHS[d.month() as usize - 1])
        }
        None => "Not brought in · Import from Avex".to_string(),
    };
    vec![
        ("Training", vec![
            ("Name", if s.name.trim().is_empty() { "Not set".into() } else { s.name.clone() }),
            ("Week", week),
            ("Session length", length),
            ("Goal and experience", format!("{} · {}", goal_word(&s.goal), exp_word(&s.experience))),
            ("Leave out", leave_out_words(&s.skips, d.skip_back)),
            ("Hidden lifts", hidden_words(&d.hidden)),
            ("Holidays", holidays_words(&d.holidays, d.today)),
        ]),
        ("In a workout", vec![
            ("Effort", effort.into()),
            ("Rest", format!("{} compound · {} isolation", clock(s.rest_compound), clock(s.rest_isolation))),
            ("Rest alert", if s.rest_alert { "On · a buzz at zero".into() } else { "Off · the countdown only".into() }),
            ("Warm-up", if s.warmup_on { "Shown before each workout".into() } else { "Off".into() }),
        ]),
        ("Cardio", vec![("Weekly goal", cardio), ("Heart rate", body)]),
        ("Phone", vec![
            ("Reminder", reminder_words(&s.reminder)),
            ("Health Connect", health_words(health)),
            ("Notifications", notes),
            ("Alarms", alarms),
        ]),
        ("Your data", vec![
            ("Store", d.store_path.clone().unwrap_or_else(|| "In memory · nothing kept".into())),
            ("Export for Relay", export),
            ("Old Avex backup", import),
        ]),
    ]
}

/// The Hidden lifts row: "None", "DB Fly", "3 left out of swaps".
pub fn hidden_words(h: &[(String, String)]) -> String {
    match h {
        [] => "None".into(),
        [one] => one.1.clone(),
        many => format!("{} left out of swaps", many.len()),
    }
}

/// A row's drawn icon, by its name.
fn row_icon(name: &str) -> &'static str {
    match name {
        "Name" => "person",
        "Week" => "calendar",
        "Session length" => "clock",
        "Goal and experience" => "target",
        "Leave out" => "minus-circle",
        "Hidden lifts" => "eye-off",
        "Holidays" => "sun",
        "Effort" => "gauge",
        "Rest" => "timer",
        "Rest alert" => "bell",
        "Warm-up" => "flame",
        "Weekly goal" => "flag",
        "Heart rate" => "heart",
        "Reminder" => "bell",
        "Health Connect" => "pulse",
        "Notifications" => "phone",
        "Alarms" => "alarm",
        _ => "note",
    }
}

/// The Leave out row: "Nothing", "Legs until Dec 12", "Legs and arms until Dec 12 · Core for good".
pub fn leave_out_words(s: &Skips, back: Option<jiff::civil::Date>) -> String {
    let of = |how: SkipFor| -> Vec<SkipPart> { SkipPart::ALL.into_iter().filter(|p| s.of(*p) == how).collect() };
    let until = back.map_or("for now".to_string(), |d| format!("until {} {}", MONTHS[d.month() as usize - 1], d.day()));
    let mut said = Vec::new();
    for (how, tail) in [(SkipFor::Week, until.as_str()), (SkipFor::Always, "for good")] {
        let parts = of(how);
        if !parts.is_empty() {
            said.push(format!("{} {tail}", crate::today::part_names(&parts)));
        }
    }
    if said.is_empty() { "Nothing".into() } else { said.join(" · ") }
}

/// A day as the holidays say it: "Thu Dec 24".
pub fn day_words(d: jiff::civil::Date) -> String {
    format!("{} {} {}", SHORT[d.weekday().to_monday_zero_offset() as usize], MONTHS[d.month() as usize - 1], d.day())
}

/// Whether a holiday's day needs its year said: not this year's, unless it is next January and
/// the holiday began this year ("Dec 28 to Jan 3").
fn says_year(d: jiff::civil::Date, start: jiff::civil::Date, today: jiff::civil::Date) -> bool {
    d.year() != today.year() && !(d.year() == today.year() + 1 && start.year() == today.year())
}

/// "Dec 24" or "Dec 1 2027" ([`says_year`]).
fn month_day(d: jiff::civil::Date, start: jiff::civil::Date, today: jiff::civil::Date) -> String {
    let m = format!("{} {}", MONTHS[d.month() as usize - 1], d.day());
    if says_year(d, start, today) { format!("{m} {}", d.year()) } else { m }
}

/// "Dec 24 to Jan 2", each day with its year only when it needs one, and a year both days share
/// said once, at the end ("Dec 1 to Dec 8 2027").
pub fn range_words(a: jiff::civil::Date, b: jiff::civil::Date, today: jiff::civil::Date) -> String {
    let first = if a.year() == b.year() { format!("{} {}", MONTHS[a.month() as usize - 1], a.day()) } else { month_day(a, a, today) };
    format!("{first} to {}", month_day(b, a, today))
}

/// [`day_words`] with the year when [`says_year`] asks for it.
fn day_words_in(d: jiff::civil::Date, start: jiff::civil::Date, today: jiff::civil::Date) -> String {
    if says_year(d, start, today) { format!("{} {}", day_words(d), d.year()) } else { day_words(d) }
}

/// The Holidays row's value: the one running or next, and how many more.
pub fn holidays_words(h: &[relay_gym::avex::Holiday], today: jiff::civil::Date) -> String {
    let Some(first) = h.first() else { return "None set".into() };
    let one = if first.start <= today {
        format!("On holiday to {}", month_day(first.end, first.start, today))
    } else {
        range_words(first.start, first.end, today)
    };
    match h.len() {
        1 => one,
        n => format!("{one} · {} more", n - 1),
    }
}

/// One category row of the index: its drawn icon, its name over its mono summary, a chevron.
/// Returns its height and whether it was tapped.
fn nav_row(cx: &mut Ctx, y: f32, icon: &'static str, name: &str, summary: &str, mark: &str) -> (f32, bool) {
    let ns = ty::t_m().size_to(17.0);
    let vs = ty::lab_s();
    let tx = X + 40.0;
    let rh = ns.lh() + 5.0 + vs.lh() + 26.0;
    let (rx, rw) = (X - 12.0, W + 24.0);
    if cx.pressed(rx, y, rw, rh) {
        cx.c.rect(rx, y, rw, rh, t::KEY_R, t::WASH);
    }
    let ty0 = y + 13.0;
    cx.c.icon(icon, X + 11.0, y + rh / 2.0, 22.0, t::MUTED);
    cx.c.text(name, tx, ty0, ns);
    cx.c.text_fit(&upper(summary), tx, ty0 + ns.lh() + 5.0, W - 40.0 - 28.0, vs);
    cx.c.icon("chevron-right", X + W - 8.0, y + rh / 2.0, 18.0, t::CAP);
    cx.mark(mark, rx, y, rw, rh);
    (rh, cx.tap(rx, y, rw, rh))
}

/// What a setting's row ends with.
#[derive(Clone, Copy, PartialEq)]
enum Trail {
    /// Nothing: the row is read, not tapped.
    Read,
    /// A chevron: it opens a sheet or a page.
    Open,
    /// A switch: the tap turns it.
    Switch(bool),
}

/// A setting's row, in the index's own shape: its drawn icon, its name over its mono value, and
/// what a tap does at its right; quieter when it opens nothing. Returns its height and whether it
/// was tapped.
fn value_row(cx: &mut Ctx, y: f32, icon: &'static str, name: &str, value: &str, trail: Trail, mark: &str) -> (f32, bool) {
    let ns = ty::t_m().size_to(16.0);
    let vs = ty::lab_s();
    let rh = ns.lh() + 4.0 + vs.lh() + 24.0;
    let (rx, rw) = (X - 12.0, W + 24.0);
    let tappable = trail != Trail::Read;
    if tappable && cx.pressed(rx, y, rw, rh) {
        cx.c.rect(rx, y, rw, rh, t::KEY_R, t::WASH);
    }
    let (tx, ty0) = (X + 40.0, y + 12.0);
    cx.c.icon(icon, X + 11.0, y + rh / 2.0, 20.0, if tappable { t::MUTED } else { t::DIM });
    let room = match trail {
        Trail::Switch(_) => kit::SWITCH_W + 12.0,
        Trail::Read => 0.0,
        _ => 28.0,
    };
    cx.c.text_fit(name, tx, ty0, W - 40.0 - room, if tappable { ns } else { ns.color(t::MUTED) });
    cx.c.text_fit(&upper(value), tx, ty0 + ns.lh() + 4.0, W - 40.0 - room, vs);
    match trail {
        Trail::Read => return (rh, false),
        Trail::Open => cx.c.icon("chevron-right", X + W - 8.0, y + rh / 2.0, 18.0, t::CAP),
        Trail::Switch(on) => kit::switch(cx, X + W - kit::SWITCH_W, y + (rh - kit::SWITCH_H) / 2.0, on),
    }
    cx.mark(mark, rx, y, rw, rh);
    (rh, cx.tap(rx, y, rw, rh))
}

/// A quiet destructive row at a page's foot: its words in the accent, what it does under them.
fn reset_row(cx: &mut Ctx, y: f32, words: &str, what: &str, mark: &str) -> (f32, bool) {
    let ns = ty::t_m().size_to(15.5).color(t::accent());
    let cs = ty::b_s().size_to(13.5).color(t::MUTED);
    let ch = cx.c.para_h(what, W, cs, 4);
    let rh = 11.0 + ns.lh() + 4.0 + ch + 12.0;
    let (rx, rw) = (X - 12.0, W + 24.0);
    if cx.pressed(rx, y, rw, rh) {
        cx.c.rect(rx, y, rw, rh, t::KEY_R, t::WASH);
    }
    cx.c.text(words, X, y + 11.0, ns);
    cx.c.para(what, X, y + 11.0 + ns.lh() + 4.0, W, cs, 4);
    cx.mark(mark, rx, y, rw, rh);
    (rh, cx.tap(rx, y, rw, rh))
}

/// The category whose page holds a row's mark (`set:rest`, `sync:take`, `export:…`).
pub fn cat_of(mark: &str) -> Option<Cat> {
    Some(match mark {
        "set:name" | "set:week" | "set:session-length" | "set:goal-and-experience" | "set:leave-out" | "set:hidden-lifts" | "set:holidays" => Cat::Training,
        m if m.starts_with("show:") => Cat::Training,
        "set:effort" | "set:rest" | "set:rest-alert" | "set:warm-up" => Cat::Workout,
        "set:weekly-goal" | "set:heart-rate" => Cat::Cardio,
        "set:reminder" | "set:health-connect" | "set:notifications" | "set:alarms" => Cat::Phone,
        "set:old-avex-backup" | "set:store" | "erase" | "data:export" | "data:delete" => Cat::Data,
        m if m.starts_with("export:") || m.starts_with("clear:") => Cat::Data,
        m if m.starts_with("sync:") => Cat::Server,
        _ => return None,
    })
}

/// One summary line for each category of the index.
pub fn summary(c: Cat, d: &ProfileData, phone: Option<Phone>, server: Option<&crate::sync::View>) -> String {
    let s = &d.settings;
    match c {
        Cat::Training => {
            let days = days_of(&s.schedule);
            let n = days.iter().filter(|d| **d).count();
            let len = s.session_minutes.map_or(String::new(), |m| format!(" · {m} min"));
            format!("{} · {}{len}", plural(n as u32, "day"), goal_word(&s.goal))
        }
        Cat::Workout => format!(
            "Rest {} / {} · {}",
            clock(s.rest_compound),
            clock(s.rest_isolation),
            if s.warmup_on { "warm-up on" } else { "warm-up off" }
        ),
        Cat::Cardio => {
            let hr = match (s.age, s.max_hr) {
                (_, Some(h)) => format!(" · max {h} bpm"),
                (Some(a), None) => format!(" · max {} bpm", 208 - (7 * a) / 10),
                (None, None) => String::new(),
            };
            format!("{} min a week{hr}", s.cardio_goal.0)
        }
        Cat::Phone => {
            let r = if s.reminder.enabled { format!("Reminder {}", hour_words(s.reminder.hour)) } else { "Reminder off".into() };
            match phone {
                Some(p) if !p.notifications => format!("{r} · notifications off"),
                _ => r,
            }
        }
        Cat::Server => server.map_or("Not set up".into(), |v| match &v.last {
            Some(last) if v.connected => format!("{} · {last}", v.status),
            _ => v.status.clone(),
        }),
        Cat::Data => {
            let w = count(d, ClearKind::Workouts);
            let c = count(d, ClearKind::Cardio);
            format!("{} · {c} cardio", plural(w, "workout"))
        }
    }
}

fn count(d: &ProfileData, k: ClearKind) -> u32 {
    d.counts.iter().find(|(c, _)| *c == k).map_or(0, |(_, n)| *n)
}

/// The Gear row's summary: the pairs owned and the stack.
pub fn gear_summary(g: &relay_gym::gear::Gear) -> String {
    let lb = |v: f64| relay_gym::units::trim_decimal(v);
    let pairs = match (g.dumbbells_lb.first(), g.dumbbells_lb.last()) {
        (Some(a), Some(b)) if g.dumbbells_lb.len() > 1 => format!("{} pairs · {}–{} lb", g.dumbbells_lb.len(), lb(*a), lb(*b)),
        (Some(a), _) => format!("1 pair · {} lb", lb(*a)),
        _ => "No dumbbells yet".into(),
    };
    match g.stack_plates {
        Some(n) => format!("{pairs} · stack {}", plural(n, "plate")),
        None => pairs,
    }
}

/// The page: the index, or the category open. Returns its height.
/// The sheet that holds a row's mark, when it is in one: Your data's Export and Delete lists, the
/// Hidden lifts. Tests and shots reach those rows by name ([`crate::app::App::reveal`]).
pub fn sheet_of(mark: &str) -> Option<Sheet> {
    match mark {
        "erase" => Some(Sheet::Delete),
        m if m.starts_with("export:") => Some(Sheet::Export),
        m if m.starts_with("clear:") => Some(Sheet::Delete),
        m if m.starts_with("show:") => Some(Sheet::Hidden),
        _ => None,
    }
}

#[allow(clippy::too_many_arguments)]
pub fn page(cx: &mut Ctx, d: Option<&ProfileData>, l: &mut Local, phone: Option<Phone>, health: Option<&relay_gym::health::Access>, server: Option<&crate::sync::View>, notice: Option<&str>, out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        if l.sub.is_some() {
            l.sub = None;
            l.scroll = Default::default();
        } else {
            out.back = true;
        }
    }
    y += open::BAR_H + 26.0;
    let title = l.sub.map_or("Settings", |c| c.title());
    let ts = open::ty::title().size_to(if l.sub.is_some() { 36.0 } else { 42.0 });
    cx.c.text(title, X, y, ts);
    y += ts.lh() + 14.0;
    if let Some(n) = notice {
        y += cx.c.para(n, X, y, W, ty::b_m().color(t::accent()), 3) + 10.0;
    }
    y += 10.0;
    let Some(d) = d else {
        cx.c.text("Reading the settings…", X, y, ty::b_m().color(t::MUTED));
        return y + 40.0;
    };
    y = match l.sub {
        None => index(cx, d, l, phone, server, y, out),
        Some(Cat::Data) => data_page(cx, d, l, y, out),
        Some(Cat::Server) => match server {
            Some(v) => server_section(cx, v, y, l, out),
            None => y,
        },
        Some(c) => category(cx, c, d, l, phone, health, y, out),
    };
    y + 36.0 + cx.c.inset_bottom
}

/// The index: one row a category, then the version.
fn index(cx: &mut Ctx, d: &ProfileData, l: &mut Local, phone: Option<Phone>, server: Option<&crate::sync::View>, mut y: f32, out: &mut Out) -> f32 {
    let mut cats = vec![Cat::Training, Cat::Workout, Cat::Cardio];
    let gear_at = cats.len();
    cats.push(Cat::Phone);
    if server.is_some() {
        cats.push(Cat::Server);
    }
    cats.push(Cat::Data);
    for (i, c) in cats.into_iter().enumerate() {
        if i == gear_at {
            let (h, tap) = nav_row(cx, y, "wrench", "Gear", &gear_summary(&d.gear), "cat:gear");
            y += h;
            if tap {
                out.gear = true;
            }
            let (h, tap) = nav_row(cx, y, "palette", "Appearance", &l.look.clone(), "cat:appearance");
            y += h;
            if tap {
                out.appearance = true;
            }
        }
        let (h, tap) = nav_row(cx, y, c.icon(), c.title(), &summary(c, d, phone, server), c.mark());
        y += h;
        if tap {
            l.sub = Some(c);
            l.error = None;
            l.scroll = Default::default();
        }
    }
    y += 36.0;
    let vs = ty::lab_s().center();
    cx.c.text(&upper(&format!("Avex RS {VERSION}")), WIDTH / 2.0, y, vs);
    y + vs.lh()
}

/// A category of settings: its rows, then its reset.
#[allow(clippy::too_many_arguments)]
fn category(cx: &mut Ctx, c: Cat, d: &ProfileData, l: &mut Local, phone: Option<Phone>, health: Option<&relay_gym::health::Access>, mut y: f32, out: &mut Out) -> f32 {
    let group = match c {
        Cat::Training => "Training",
        Cat::Workout => "In a workout",
        Cat::Cardio => "Cardio",
        _ => "Phone",
    };
    let all = rows(d, phone, health);
    let Some((_, rs)) = all.into_iter().find(|(g, _)| *g == group) else { return y };
    for (name, value) in rs {
        let tappable = !(matches!(name, "Notifications" | "Alarms") && phone.is_none_or(|p| match name {
            "Notifications" => p.notifications,
            _ => p.exact_alarms,
        })) && !(name == "Health Connect" && health.is_none_or(|h| !h.available));
        let key = format!("set:{}", name.to_lowercase().replace(' ', "-"));
        let trail = match name {
            _ if !tappable => Trail::Read,
            "Hidden lifts" if d.hidden.is_empty() => Trail::Read,
            "Rest alert" => Trail::Switch(d.settings.rest_alert),
            "Warm-up" => Trail::Switch(d.settings.warmup_on),
            _ => Trail::Open,
        };
        let (h, tap) = value_row(cx, y, row_icon(name), name, &value, trail, &key);
        y += h;
        if tap {
            l.error = None;
            if name == "Health Connect" {
                out.health = Some(health.is_some_and(|h| h.granted.is_empty()));
            } else {
                open_row(name, d, l, out);
            }
        }
    }
    y += 30.0;
    let s = &d.settings;
    let (words, what) = match c {
        Cat::Training => ("Reset training", "A new program on your days with the starting goal, experience and length. Asks first; your workouts stay."),
        Cat::Workout => ("Reset in a workout", "Effort, rest times, the rest alert and the warm-up go back to how Avex RS starts."),
        Cat::Cardio => ("Reset cardio", "The weekly goal goes back to the default, and age and max heart rate are cleared."),
        _ => ("Reset the reminder", "The training reminder, its hour and quiet hours go back to how Avex RS starts."),
    };
    let (h, tap) = reset_row(cx, y, words, what, "reset");
    y += h;
    if tap {
        match c {
            Cat::Training => {
                let days = days_of(&s.schedule);
                if days.iter().any(|d| *d) {
                    l.confirm = Some(Confirm::Rebuild(days, GOALS[0].0.to_string(), "intermediate".into(), None));
                } else {
                    l.error = Some("Set your weekdays first: a program needs at least one.".into());
                }
            }
            Cat::Workout => out.reset = Some((
                SettingsGroup::Workout,
                vec![
                    SettingEdit::RestAlert(s.rest_alert),
                    SettingEdit::EffortPrompt(s.effort_prompt.clone()),
                    SettingEdit::Warmup(s.warmup_on),
                    SettingEdit::Rest { compound: s.rest_compound, isolation: s.rest_isolation },
                ],
                "In a workout is back to the defaults".into(),
            )),
            Cat::Cardio => out.reset = Some((
                SettingsGroup::Cardio,
                vec![
                    SettingEdit::CardioGoal(s.cardio_goal.1.then_some(s.cardio_goal.0)),
                    SettingEdit::Age(s.age),
                    SettingEdit::MaxHr(s.max_hr),
                ],
                "Cardio is back to the defaults".into(),
            )),
            _ => out.reset = Some((
                SettingsGroup::Phone,
                vec![
                    SettingEdit::ReminderHour(s.reminder.hour),
                    SettingEdit::QuietHours(s.reminder.quiet.is_some()),
                    SettingEdit::Reminder(s.reminder.enabled),
                ],
                "The reminder is back to the defaults".into(),
            )),
        }
    }
    if let Some(e) = &l.error
        && l.sheet.is_none()
    {
        y += 8.0 + cx.c.para(e, X, y + 8.0, W, ty::b_m().color(t::accent()), 3);
    }
    y
}

/// "1 workout", "3 workouts".
fn plural(n: u32, one: &str) -> String {
    if n == 1 { format!("1 {one}") } else { format!("{n} {one}s") }
}

/// A delete's confirm title, naming what goes.
pub fn clear_title(k: ClearKind) -> &'static str {
    match k {
        ClearKind::Workouts => "Delete every workout?",
        ClearKind::Cardio => "Delete every cardio session?",
        ClearKind::Body => "Delete body readings?",
        ClearKind::Photos => "Delete every progress photo?",
        ClearKind::Coach => "Delete the coach's history?",
        ClearKind::Lessons => "Forget the lessons read?",
    }
}

/// The rows an export would hold past its header (the backup always holds the settings).
pub fn export_rows(k: ExportKind, d: &ProfileData) -> u32 {
    match k {
        ExportKind::Backup => 1,
        ExportKind::Workouts => count(d, ClearKind::Workouts),
        ExportKind::Cardio => count(d, ClearKind::Cardio),
        ExportKind::Body => count(d, ClearKind::Body),
        ExportKind::Relay => count(d, ClearKind::Workouts) + count(d, ClearKind::Cardio),
    }
}

/// What each export is, in a few words.
fn export_words(k: ExportKind, d: &ProfileData) -> (&'static str, String) {
    match k {
        ExportKind::Backup => ("Full backup", "Everything in one file · SQLite".into()),
        ExportKind::Workouts => ("Workouts", format!("{}, one row a set · CSV", plural(count(d, ClearKind::Workouts), "workout"))),
        ExportKind::Cardio => ("Cardio", format!("{} · CSV", plural(count(d, ClearKind::Cardio), "session"))),
        // Its count also holds check-ins, which the CSV leaves out: no figure here.
        ExportKind::Body => ("Body", "Weigh-ins and measurements · CSV".into()),
        ExportKind::Relay => ("Training history", "The file Relay reads · JSON".into()),
    }
}

/// What each delete removes, and its count in words.
fn clear_words(k: ClearKind, n: u32) -> (&'static str, String) {
    let w = |one: &str, many: &str| if n == 1 { format!("1 {one}") } else { format!("{n} {many}") };
    match k {
        ClearKind::Workouts => ("Workouts", w("workout", "workouts") + " · their sets and records"),
        ClearKind::Cardio => ("Cardio", w("session", "sessions")),
        ClearKind::Body => ("Body", w("reading", "readings") + " · weigh-ins and check-ins"),
        ClearKind::Photos => ("Progress photos", w("photo", "photos")),
        ClearKind::Coach => ("Coach history", w("entry", "entries") + " · changes and weekly passes"),
        ClearKind::Lessons => ("Lessons read", if n == 0 { "None".into() } else { "Which lessons you opened and finished".into() }),
    }
}

/// Your data: one row to export, one to import, one to delete (each list opens as a sheet), then
/// where the store is.
fn data_page(cx: &mut Ctx, d: &ProfileData, l: &mut Local, mut y: f32, out: &mut Out) -> f32 {
    let all = rows(d, None, None);
    let mine = all.into_iter().find(|(g, _)| *g == "Your data").map(|(_, r)| r).unwrap_or_default();
    let of = |n: &str| mine.iter().find(|(k, _)| *k == n).map(|(_, v)| v.clone()).unwrap_or_default();
    let (w, c) = (count(d, ClearKind::Workouts), count(d, ClearKind::Cardio));
    let (h, tap) = value_row(cx, y, "export", "Export", "A backup or a spreadsheet", Trail::Open, "data:export");
    y += h;
    if tap {
        l.sheet = Some(Sheet::Export);
    }
    let brought = if d.settings.imported.is_some() { of("Old Avex backup") } else { "From an old Avex backup".into() };
    let (h, tap) = value_row(cx, y, "import", "Import", &brought, Trail::Open, "set:old-avex-backup");
    y += h;
    if tap {
        open_row("Old Avex backup", d, l, out);
    }
    let (h, tap) = value_row(cx, y, "trash", "Delete", &format!("{} · {c} cardio", plural(w, "workout")), Trail::Open, "data:delete");
    y += h;
    if tap {
        l.sheet = Some(Sheet::Delete);
    }
    y += 36.0;
    let vs = ty::lab_s();
    cx.c.text_fit(&upper(&format!("Store · {}", of("Store"))), X, y, W, vs);
    y += vs.lh() + 6.0;
    cx.c.text(&upper(&format!("Avex RS {VERSION}")), X, y, vs);
    y + vs.lh()
}

/// A row of a list sheet: its name over its mono line, a drawn mark at its right when a tap does
/// something. Returns its height and whether it was tapped.
#[allow(clippy::too_many_arguments)]
fn sheet_row(cx: &mut Ctx, x: f32, y: f32, w: f32, name: &str, line: &str, icon: Option<&'static str>, mark: &str) -> (f32, bool) {
    let ns = ty::t_m().size_to(16.0);
    let vs = ty::lab_s();
    let rh = ns.lh() + 4.0 + vs.lh() + 20.0;
    let Some(icon) = icon else {
        cx.c.text_fit(name, x + 8.0, y + 10.0, w - 16.0, ns.color(t::MUTED));
        cx.c.text_fit(&upper(line), x + 8.0, y + 10.0 + ns.lh() + 4.0, w - 16.0, vs);
        return (rh, false);
    };
    if cx.pressed(x, y, w, rh) {
        cx.c.rect(x, y, w, rh, t::KEY_R, t::WASH);
    }
    cx.c.text_fit(name, x + 8.0, y + 10.0, w - 52.0, ns);
    cx.c.text_fit(&upper(line), x + 8.0, y + 10.0 + ns.lh() + 4.0, w - 52.0, vs);
    cx.c.icon(icon, x + w - 18.0, y + rh / 2.0, 18.0, t::CAP);
    cx.mark(mark, x, y, w, rh);
    (rh, cx.tap(x, y, w, rh))
}

/// A list sheet's row height ([`sheet_row`]).
fn sheet_row_h() -> f32 {
    ty::t_m().size_to(16.0).lh() + 4.0 + ty::lab_s().lh() + 20.0
}

/// "This phone: 412 workouts · 30 cardio · last 28 Nov".
pub fn holds_words(who: &str, h: &relay_gym::sync_wire::Holds) -> String {
    let w = |n: u32, one: &str, many: &str| if n == 1 { format!("1 {one}") } else { format!("{n} {many}") };
    let last = h.last_at.and_then(|ms| jiff::Timestamp::from_millisecond(ms).ok()).map(|t| {
        let d = t.to_zoned(jiff::tz::TimeZone::UTC).date();
        format!(" · last {} {} {}", d.day(), MONTHS[d.month() as usize - 1], d.year())
    });
    format!("{who}: {} · {}{}", w(h.sessions, "workout", "workouts"), w(h.cardio, "cardio session", "cardio sessions"), last.unwrap_or_default())
}

/// The question's title.
pub fn question_title(k: crate::sync_store::Asked) -> &'static str {
    use crate::sync_store::Asked;
    match k {
        Asked::BothHold => "This phone and your server both hold workouts",
        Asked::Stale => "Your server's copy was replaced, and changes here never went to it",
        Asked::Fewer => "Your server's copy holds far fewer workouts than this phone",
        Asked::Moved => "This phone changed while your server's copy was on its way",
    }
}

pub const KEEP: &str = "Keep this phone's";
pub const KEEP_WHAT: &str = "Keeping this phone's replaces your server's copy; a copy of the old one is kept there.";
pub const TAKE: &str = "Take your server's";
pub const TAKE_WHAT: &str = "Taking your server's puts it in place of this phone's; a copy of this phone's is kept here first.";

/// The "Your server" section (RS_SYNC.md section 4): Connect, or connected to which host; last
/// synced when; one line for a problem; the both-hold question with both sides' counts and last
/// dates; Sync now and Disconnect; the photos line.
fn server_section(cx: &mut Ctx, v: &crate::sync::View, mut y: f32, l: &mut Local, out: &mut Out) -> f32 {
    let hs = ty::lab_l();
    let ns = ty::t_m().size_to(15.5);
    let vs = ty::lab_s();
    let cap = ty::b_s().size_to(13.5).color(t::MUTED);
    let _ = hs;
    cx.c.text(&v.status, X, y, ns);
    y += ns.lh() + 4.0;
    let sub = match &v.last {
        Some(last) => format!("{} · {last}", v.host),
        None => v.host.clone(),
    };
    cx.c.text_fit(&upper(&sub), X, y, W, vs);
    y += vs.lh() + 12.0;
    if let Some(p) = &v.problem {
        y += cx.c.para(p, X, y, W, ty::b_m().size_to(14.5).color(if v.connected { t::accent() } else { t::MUTED }), 4) + 12.0;
    }
    if let Some(q) = &v.question {
        y += cx.c.para(question_title(q.kind), X, y, W, ty::t_m().size_to(15.5).semi(), 3) + 8.0;
        y += cx.c.para(&holds_words("This phone", &q.phone), X, y, W, cap, 2) + 2.0;
        y += cx.c.para(&holds_words("Your server", &q.server), X, y, W, cap, 2) + 10.0;
        y += cx.c.para("Nothing is sent until you choose.", X, y, W, cap, 2) + 12.0;
        let (h, keep) = kit::outlined(cx, X, y, W, KEEP);
        cx.mark("sync:keep", X, y, W, h);
        y += h + 6.0;
        y += cx.c.para(KEEP_WHAT, X, y, W, cap, 3) + 10.0;
        let (h, take) = kit::outlined(cx, X, y, W, TAKE);
        cx.mark("sync:take", X, y, W, h);
        y += h + 6.0;
        y += cx.c.para(TAKE_WHAT, X, y, W, cap, 3) + 14.0;
        if keep {
            out.sync = Some(SyncAct::Keep);
        } else if take {
            out.sync = Some(SyncAct::Take);
        }
    }
    if !v.connected {
        if !v.connecting {
            let (h, tap) = kit::light(cx, X, y, W, "Connect");
            cx.mark("sync:connect", X, y, W, h);
            y += h + 8.0;
            y += cx.c.para("Your server's bot sends you a message on Discord; tap Allow there. Avex RS never asks by itself.", X, y, W, cap, 3) + 12.0;
            if tap {
                out.sync = Some(SyncAct::Connect);
            }
        }
    } else {
        let kw = (W - 8.0) / 2.0;
        if !v.syncing && v.question.is_none() {
            let (h, now) = kit::outlined(cx, X, y, kw, "Sync now");
            cx.mark("sync:now", X, y, kw, h);
            if now {
                out.sync = Some(SyncAct::SyncNow);
            }
        }
        let (h, off) = kit::outlined(cx, X + kw + 8.0, y, kw, "Disconnect");
        cx.mark("sync:disconnect", X + kw + 8.0, y, kw, h);
        if off {
            l.confirm = Some(Confirm::Disconnect);
        }
        y += h + 14.0;
    }
    y += cx.c.para(crate::sync::PHOTOS, X, y, W, cap, 2) + 10.0;
    y
}

fn open_row(name: &str, d: &ProfileData, l: &mut Local, out: &mut Out) {
    let s = &d.settings;
    match name {
        "Name" => l.sheet = Some(Sheet::Name),
        "Week" => l.sheet = Some(Sheet::Week(days_of(&s.schedule))),
        "Session length" => l.sheet = Some(Sheet::Length(s.session_minutes)),
        "Goal and experience" => l.sheet = Some(Sheet::Goal(s.goal.clone(), s.experience.clone())),
        "Leave out" => {
            let (picked, days) = leave_out_start(&s.skips, d.skip_back, d.today);
            l.sheet = Some(Sheet::LeaveOut(picked, days));
        }
        "Hidden lifts" => l.sheet = Some(Sheet::Hidden),
        "Effort" => l.sheet = Some(Sheet::Effort),
        "Rest" => l.sheet = Some(Sheet::Rest(s.rest_compound, s.rest_isolation)),
        "Rest alert" => out.cmds.push(Cmd::Setting(SettingEdit::RestAlert(!s.rest_alert))),
        "Warm-up" => out.cmds.push(Cmd::Setting(SettingEdit::Warmup(!s.warmup_on))),
        "Weekly goal" => l.sheet = Some(Sheet::Cardio),
        "Holidays" => {
            // The next free day after the last one set, from tomorrow.
            let from = d.holidays.iter().map(|h| h.end.tomorrow().unwrap_or(h.end)).max().unwrap_or(d.today).max(d.today.tomorrow().unwrap_or(d.today));
            l.sheet = Some(Sheet::Holidays(from, 7));
        }
        "Heart rate" => l.sheet = Some(Sheet::Body),
        "Notifications" => out.system = Some("notifications"),
        "Alarms" => out.system = Some("alarms"),
        "Old Avex backup" => l.confirm = Some(Confirm::Import),
        "Reminder" => {
            let mut p = s.reminder;
            p.enabled = true;
            l.sheet = Some(Sheet::Reminder(p));
        }
        _ => {}
    }
}

/// A choice chip; true when tapped.
fn chip(cx: &mut Ctx, x: f32, y: f32, words: &str, on: bool, mark: String) -> (f32, bool) {
    let s = ty::t_s().size_to(15.0);
    let w = cx.c.measure(words, s) + 28.0;
    let h = 36.0;
    // The one chosen lifted with an ink edge: a sheet's red is its key.
    if on {
        cx.c.rect(x, y, w, h, t::KEY_R, t::tile2());
    }
    cx.c.outline(x, y, w, h, t::KEY_R, if on { 1.5 } else { t::HAIR }, if on { t::INK } else { t::outline() });
    cx.c.text(words, x + w / 2.0, y + (h - s.lh()) / 2.0, s.center().color(if on { t::INK } else { t::MUTED }));
    cx.mark(mark, x, y - 4.0, w, h + 8.0);
    (w, cx.tap(x, y - 4.0, w, h + 8.0))
}

/// A field row in a sheet: its label, the typed value with the caret, the unit.
#[allow(clippy::too_many_arguments)]
fn field_row(cx: &mut Ctx, id: &str, label: &str, value: &str, unit: &str, x: f32, y: f32, w: f32) {
    let fh = 58.0;
    let on = cx.focus.is(id);
    cx.c.rect(x, y, w, fh, t::TILE_R, t::tile());
    if on {
        cx.c.outline(x, y, w, fh, t::TILE_R, t::HAIR, t::accent());
    }
    cx.c.text(&upper(label), x + 16.0, y + (fh - ty::lab_m().lh()) / 2.0, ty::lab_m());
    let fs = ty::h_s().size_to(22.0);
    let text = if on { cx.focus.text.clone() } else { value.to_string() };
    let us = ty::b_m().size_to(15.0).color(t::MUTED);
    let uw = if unit.is_empty() { 0.0 } else { cx.c.measure(unit, us) + 8.0 };
    let tw = cx.c.measure(&text, fs);
    let tx = x + w - 16.0 - uw - tw;
    cx.c.text(&text, tx, y + (fh - fs.lh()) / 2.0, fs);
    if on {
        kit::caret(cx, "", tx + tw, y + (fh - fs.lh()) / 2.0, fs.lh(), fs);
    }
    if !unit.is_empty() {
        cx.c.text(unit, x + w - 16.0, y + (fh - us.lh()) / 2.0 + 3.0, us.right());
    }
    cx.mark(id, x, y, w, fh);
    let kb = if id == NAME_FIELD { kit::Kb::Text } else { kit::Kb::Number };
    kit::field(cx, id, [x, y, w, fh], value, kb);
}

/// The text a field holds now: what is typed while it has the keyboard, else `typed` (kept from
/// before), else the store's value.
fn held(cx: &Ctx, id: &str, typed: &mut std::collections::HashMap<String, String>, stored: String) -> String {
    if cx.focus.is(id) {
        typed.insert(id.to_string(), cx.focus.text.clone());
    }
    typed.get(id).cloned().unwrap_or(stored)
}

/// Reads an optional whole number in a range; empty is `None` (the default).
pub fn read_opt(t: &str, what: &str, lo: i32, hi: i32) -> Result<Option<i32>, String> {
    let t = t.trim();
    if t.is_empty() {
        return Ok(None);
    }
    match t.parse::<i32>() {
        Ok(v) if (lo..=hi).contains(&v) => Ok(Some(v)),
        _ => Err(format!("{what} is a whole number from {lo} to {hi}, or empty.")),
    }
}

/// The open sheet. The typed text of its fields is kept in `typed` between frames.
pub fn sheet(cx: &mut Ctx, d: &ProfileData, l: &mut Local, typed: &mut std::collections::HashMap<String, String>, bottom: f32, out: &mut Out) {
    let Some(sh) = l.sheet.clone() else { return };
    let s = &d.settings;
    let x = 16.0;
    let w = WIDTH - 32.0;
    let hs = ty::lab_l().color(t::MUTED);
    let cap = ty::b_s().size_to(13.0).color(t::MUTED);
    let (title, body_h) = match &sh {
        Sheet::Name => ("Your name", 70.0),
        Sheet::Week(_) => ("Week", 190.0),
        Sheet::Length(_) => ("Session length", 150.0),
        Sheet::Goal(..) => ("Goal and experience", 210.0),
        Sheet::Cardio => ("Cardio goal", 100.0),
        Sheet::Body => ("Heart rate", 170.0),
        Sheet::Rest(..) => ("Rest", 150.0),
        Sheet::Effort => ("When to ask for effort", 170.0),
        Sheet::Reminder(_) => ("Reminder", 230.0),
        Sheet::Holidays(..) => ("Holidays", 186.0 + 52.0 * d.holidays.len() as f32),
        Sheet::LeaveOut(..) => ("Leave out", leave_out_h()),
        Sheet::Hidden => ("Hidden lifts", 52.0 * d.hidden.len().max(1) as f32 + 44.0),
        Sheet::Export => ("Export", ExportKind::ALL.len() as f32 * sheet_row_h() + 44.0),
        Sheet::Delete => ("Delete", (ClearKind::ALL.len() + 1) as f32 * sheet_row_h() + 62.0),
    };
    let err_h = if l.error.is_some() { 44.0 } else { 0.0 };
    let key_h = if sh.is_list() { 0.0 } else { 70.0 };
    let h = 22.0 + hs.lh() + 16.0 + body_h + err_h + key_h + 24.0;
    let top = crate::workout::sheet_frame(cx, h, bottom, 1.0);
    let mut y = top + 22.0;
    cx.c.text(&upper(title), x + 8.0, y, hs);
    y += hs.lh() + 16.0;
    let mut save: Option<Cmd> = None;
    let mut save_words = "Save";
    let mut rebuild = None;
    let mut second: Option<&str> = None;
    match sh {
        Sheet::Name => {
            let v = held(cx, NAME_FIELD, typed, s.name.clone());
            field_row(cx, NAME_FIELD, "Name", &v, "", x, y, w);
            y += 70.0;
            save = Some(Cmd::Setting(SettingEdit::Name(v)));
        }
        Sheet::Week(days) => {
            let mut days = days;
            let _ = &save;
            let dw = (w - 6.0 * 8.0) / 7.0;
            for i in 0..7 {
                let dx = x + i as f32 * (dw + 8.0);
                let on = days[i];
                // A day on: lifted with an ink edge, as the chips (the sheet's red is its key).
                cx.c.rect(dx, y, dw, 44.0, t::KEY_R, if on { t::tile2() } else { t::tile() });
                if on {
                    cx.c.outline(dx, y, dw, 44.0, t::KEY_R, 1.5, t::INK);
                }
                cx.c.text(LETTERS[i], dx + dw / 2.0, y + (44.0 - ty::t_m().lh()) / 2.0, ty::t_m().semi().center().color(if on { t::INK } else { t::CAP }));
                cx.mark(format!("weekday:{}", SHORT[i].to_lowercase()), dx, y, dw, 44.0);
                if cx.tap(dx, y, dw, 44.0) {
                    days[i] = !days[i];
                    l.sheet = Some(Sheet::Week(days));
                }
            }
            y += 60.0;
            let n = days.iter().filter(|d| **d).count();
            let have = s.day_names.len();
            let words = if n == have {
                format!("The program has {have} days: {}. Move them to these weekdays, or build a new program.", and_list(&s.day_names))
            } else {
                format!("{n} days a week needs a new program; the {have} days of this one ({}) are replaced.", and_list(&s.day_names))
            };
            y += cx.c.para(&words, x + 8.0, y, w - 16.0, cap, 4) + 14.0;
            if n == 0 {
                l.error = Some("Pick at least one day.".into());
            } else if n == have {
                save_words = "Move the days";
                save = Some(Cmd::MoveDays(days));
                second = Some("New program");
                rebuild = Some((days, s.goal.clone(), s.experience.clone(), s.session_minutes));
            } else {
                save_words = "Rebuild the program";
                rebuild = Some((days, s.goal.clone(), s.experience.clone(), s.session_minutes));
            }
            y = y.max(top + 22.0 + hs.lh() + 16.0 + 190.0 - 70.0);
        }
        Sheet::Length(m) => {
            let mut cx_ = x;
            let mut cy = y;
            for v in [None, Some(30), Some(45), Some(60), Some(75), Some(90)] {
                let words = v.map_or("Any".to_string(), |m| format!("{m} min"));
                let (cw, hit) = chip(cx, cx_, cy, &words, m == v, format!("length:{}", v.map_or("any".into(), |m| m.to_string())));
                if hit {
                    l.sheet = Some(Sheet::Length(v));
                }
                cx_ += cw + 8.0;
                if cx_ > x + w - 80.0 {
                    cx_ = x;
                    cy += 46.0;
                }
            }
            y = cy + 56.0;
            cx.c.para("A new length rebuilds the program: accessory sets go first, then whole accessories, never the heavy lift.", x + 8.0, y, w - 16.0, cap, 3);
            save_words = "Rebuild the program";
            rebuild = (m != s.session_minutes).then(|| (days_of(&s.schedule), s.goal.clone(), s.experience.clone(), m));
            y = top + 22.0 + hs.lh() + 16.0 + 150.0;
        }
        Sheet::Goal(g, e) => {
            let mut cx_ = x;
            let mut cy = y;
            for (code, word) in GOALS {
                let (cw, hit) = chip(cx, cx_, cy, word, g == code, format!("goal:{code}"));
                if hit {
                    l.sheet = Some(Sheet::Goal(code.into(), e.clone()));
                }
                cx_ += cw + 8.0;
                if cx_ > x + w - 120.0 {
                    cx_ = x;
                    cy += 46.0;
                }
            }
            cy += 56.0;
            cx_ = x;
            for (code, word) in EXPERIENCE {
                let (cw, hit) = chip(cx, cx_, cy, word, e == code, format!("experience:{code}"));
                if hit {
                    l.sheet = Some(Sheet::Goal(g.clone(), code.into()));
                }
                cx_ += cw + 8.0;
            }
            save_words = "Rebuild the program";
            rebuild = (g != s.goal || e != s.experience).then(|| (days_of(&s.schedule), g.clone(), e.clone(), s.session_minutes));
            y = top + 22.0 + hs.lh() + 16.0 + 210.0;
        }
        Sheet::Cardio => {
            let v = held(cx, CARDIO_FIELD, typed, if s.cardio_goal.1 { s.cardio_goal.0.to_string() } else { String::new() });
            field_row(cx, CARDIO_FIELD, "Minutes a week", &v, "min", x, y, w);
            y += 66.0;
            cx.c.text("Empty is the default, 150.", x + 8.0, y, cap);
            y += 34.0;
        }
        Sheet::Body => {
            let a = held(cx, AGE_FIELD, typed, s.age.map(|a| a.to_string()).unwrap_or_default());
            field_row(cx, AGE_FIELD, "Age", &a, "years", x, y, w);
            y += 68.0;
            let hr = held(cx, HR_FIELD, typed, s.max_hr.map(|a| a.to_string()).unwrap_or_default());
            field_row(cx, HR_FIELD, "Max heart rate", &hr, "bpm", x, y, w);
            y += 66.0;
            y += cx.c.para("The cardio zones read these. A max set by hand wins over the one from your age; empty clears it.", x + 8.0, y, w - 16.0, cap, 3);
        }
        Sheet::Rest(c, i) => {
            for (k, (label, v)) in [("Compound", c), ("Isolation", i)].iter().enumerate() {
                let fs = ty::h_s().size_to(24.0);
                cx.c.text(&upper(label), x + 8.0, y + (48.0 - ty::lab_m().lh()) / 2.0, ty::lab_m());
                cx.c.text(&clock(*v), x + w / 2.0 + 10.0, y + (48.0 - fs.lh()) / 2.0, fs.center());
                for (dx, step, word) in [(w - 108.0, -15i32, "minus"), (w - 52.0, 15, "plus")] {
                    cx.c.outline(x + dx, y + 2.0, 44.0, 44.0, t::KEY_R, t::HAIR, t::outline());
                    cx.c.text(if step < 0 { "−" } else { "+" }, x + dx + 22.0, y + 2.0 + (44.0 - ty::t_l().lh()) / 2.0, ty::t_l().center());
                    cx.mark(format!("rest-{}:{word}", label.to_lowercase()), x + dx, y + 2.0, 44.0, 44.0);
                    if cx.tap(x + dx, y + 2.0, 44.0, 44.0) {
                        let nv = (*v as i32 + step).clamp(30, 600) as u32;
                        l.sheet = Some(if k == 0 { Sheet::Rest(nv, i) } else { Sheet::Rest(c, nv) });
                    }
                }
                y += 56.0;
            }
            y += cx.c.para("The rest before a lift's next set when it has none of its own. The coach still bends it by your pace.", x + 8.0, y, w - 16.0, cap, 3);
            save = Some(Cmd::Setting(SettingEdit::Rest { compound: c, isolation: i }));
        }
        Sheet::Effort => {
            let rh = 50.0;
            for (k, (code, word)) in [("last", "After the last set"), ("every", "After every set"), ("off", "Never")].iter().enumerate() {
                crate::workout::member(cx, x, y, w, rh, k == 0, k == 2);
                let on = s.effort_prompt == *code;
                cx.c.text(word, x + 18.0, y + (rh - ty::t_m().lh()) / 2.0, ty::t_m().semi().color(if on { t::accent() } else { t::INK }));
                if on {
                    cx.c.icon("check", x + w - 24.0, y + rh / 2.0, 18.0, t::accent());
                }
                cx.mark(format!("effort:{code}"), x, y, w, rh);
                if cx.tap(x, y, w, rh) {
                    out.cmds.push(Cmd::Setting(SettingEdit::EffortPrompt(code.to_string())));
                    l.sheet = None;
                }
                y += rh + 2.0;
            }
            y += 12.0;
            cx.c.para("\u{201c}How many more could you have done?\u{201d} under a lift.", x + 8.0, y, w - 16.0, cap, 2);
            y = top + 22.0 + hs.lh() + 16.0 + 170.0;
        }
        Sheet::Reminder(p) => {
            let mut p = p;
            let mut cx_ = x;
            for (on, word) in [(true, "On"), (false, "Off")] {
                let (cw, hit) = chip(cx, cx_, y, word, p.enabled == on, format!("reminder:{}", word.to_lowercase()));
                if hit {
                    p.enabled = on;
                }
                cx_ += cw + 8.0;
            }
            y += 56.0;
            let fs = ty::h_s().size_to(24.0);
            cx.c.text(&upper("At"), x + 8.0, y + (48.0 - ty::lab_m().lh()) / 2.0, ty::lab_m());
            cx.c.text(&hour_words(p.hour), x + w / 2.0 + 10.0, y + (48.0 - fs.lh()) / 2.0, fs.center());
            for (dx, step, word) in [(w - 108.0, 23u8, "minus"), (w - 52.0, 1, "plus")] {
                cx.c.outline(x + dx, y + 2.0, 44.0, 44.0, t::KEY_R, t::HAIR, t::outline());
                cx.c.text(if word == "minus" { "−" } else { "+" }, x + dx + 22.0, y + 2.0 + (44.0 - ty::t_l().lh()) / 2.0, ty::t_l().center());
                cx.mark(format!("reminder-hour:{word}"), x + dx, y + 2.0, 44.0, 44.0);
                if cx.tap(x + dx, y + 2.0, 44.0, 44.0) {
                    p.hour = (p.hour + step) % 24;
                }
            }
            y += 58.0;
            let (qa, qb) = p.quiet.unwrap_or(relay_gym::reminder::DEFAULT_QUIET);
            let (_, hit) = chip(cx, x, y, &format!("Quiet {} to {}", hour_words(qa), hour_words(qb)), p.quiet.is_some(), "reminder:quiet".into());
            if hit {
                p.quiet = if p.quiet.is_some() { None } else { Some((qa, qb)) };
            }
            y += 50.0;
            let note = if p.quiet_at(p.hour) {
                "That hour is inside quiet hours: no reminder comes."
            } else {
                "Only on a training day you have not trained yet, naming the day's workout. Never on a rest day, or on a holiday set in Training."
            };
            y += cx.c.para(note, x + 8.0, y, w - 16.0, cap, 3);
            y = y.max(top + 22.0 + hs.lh() + 16.0 + 230.0 - 10.0);
            if Sheet::Reminder(p) != sh {
                l.sheet = Some(Sheet::Reminder(p));
            }
            save = Some(Cmd::Setting(SettingEdit::Reminder(p.enabled)));
        }
        Sheet::LeaveOut(picked0, days0) => {
            let _ = &save;
            let (mut picked, mut days) = (picked0, days0);
            leave_out_body(cx, x, y, w, &mut picked, &mut days, d.today);
            y += leave_out_h();
            if Sheet::LeaveOut(picked, days) != sh {
                l.sheet = Some(Sheet::LeaveOut(picked, days));
            }
        }
        Sheet::Hidden => {
            // Each lift hidden from swaps with "Show again" (the row is the tap); it leaves the
            // list at once, and the sheet closes with the last one.
            let ns = ty::t_m().size_to(16.0);
            let key = ty::t_s().size_to(14.0);
            for (id, name) in &d.hidden {
                let kh = key.lh() + 14.0;
                let kw = cx.c.measure("Show again", key) + 26.0;
                cx.c.text_fit(name, x + 8.0, y + (52.0 - ns.lh()) / 2.0, w - kw - 24.0, ns);
                let (_, tapped) = kit::pill(cx, x + w - 8.0, y + (52.0 - kh) / 2.0, "Show again", key);
                cx.mark(format!("show:{id}"), x, y, w, 52.0);
                if tapped || cx.tap(x, y, w, 52.0) {
                    out.cmds.push(Cmd::ShowAgain(id.clone()));
                    if d.hidden.len() == 1 {
                        l.sheet = None;
                    }
                }
                y += 52.0;
            }
            if d.hidden.is_empty() {
                cx.c.text("None hidden", x + 8.0, y + (52.0 - ns.lh()) / 2.0, ns.color(t::MUTED));
                y += 52.0;
            }
            cx.c.para("A lift you hide from a swap list stays out of swaps until you show it again.", x + 8.0, y + 6.0, w - 16.0, cap, 2);
            y += 44.0;
        }
        Sheet::Export => {
            for k in ExportKind::ALL {
                let (name, what) = export_words(k, d);
                let key = format!("export:{}", name.to_lowercase().replace(' ', "-"));
                // A file of headers only is not offered: the row reads "None yet".
                let some = export_rows(k, d) > 0;
                let (h, tap) = sheet_row(cx, x, y, w, name, if some { &what } else { "None yet" }, some.then_some("arrow-down"), &key);
                y += h;
                if tap {
                    out.export = Some(k);
                    l.sheet = None;
                }
            }
            cx.c.para("Each is saved where you pick. CSV opens in any spreadsheet.", x + 8.0, y + 6.0, w - 16.0, cap, 2);
            y += 44.0;
        }
        Sheet::Delete => {
            for k in ClearKind::ALL {
                let n = count(d, k);
                let (name, what) = clear_words(k, n);
                let key = format!("clear:{}", name.to_lowercase().replace(' ', "-"));
                let (h, tap) = sheet_row(cx, x, y, w, name, if n == 0 { "None" } else { &what }, (n > 0).then_some("chevron-right"), &key);
                y += h;
                if tap {
                    l.confirm = Some(Confirm::Clear(k, n));
                    l.sheet = None;
                }
            }
            // Everything, in the accent: the one that starts the app over.
            let rh = sheet_row_h();
            if cx.pressed(x, y, w, rh) {
                cx.c.rect(x, y, w, rh, t::KEY_R, t::WASH);
            }
            let ns = ty::t_m().size_to(16.0).color(t::accent());
            cx.c.text("Erase everything", x + 8.0, y + 10.0, ns);
            cx.c.text_fit(&upper("Every workout, setting, photo and the program"), x + 8.0, y + 10.0 + ns.lh() + 4.0, w - 16.0, ty::lab_s());
            cx.mark("erase", x, y, w, rh);
            if cx.tap(x, y, w, rh) {
                l.confirm = Some(Confirm::Erase);
                l.sheet = None;
            }
            y += rh;
            cx.c.para("Each asks first, and a copy of the store is kept on this phone before anything goes.", x + 8.0, y + 8.0, w - 16.0, cap, 2);
            y += 62.0;
        }
        Sheet::Holidays(from, days) => {
            // The ones set, each with Remove (the row is the tap).
            let ns = ty::t_m().size_to(16.0);
            let key = ty::t_s().size_to(14.0);
            for h in &d.holidays {
                let n = (h.end - h.start).get_days() + 1;
                // A row that says a year drops the weekdays, so it fits beside its Remove key.
                let days = if says_year(h.start, h.start, d.today) || says_year(h.end, h.start, d.today) {
                    range_words(h.start, h.end, d.today)
                } else {
                    format!("{} to {}", day_words(h.start), day_words(h.end))
                };
                let words = format!("{days} · {n} day{}", if n == 1 { "" } else { "s" });
                let kh = key.lh() + 14.0;
                let kw = cx.c.measure("Remove", key) + 26.0;
                cx.c.text_fit(&words, x + 8.0, y + (52.0 - ns.lh()) / 2.0, w - kw - 24.0, ns);
                let (_, tapped) = kit::pill(cx, x + w - 8.0, y + (52.0 - kh) / 2.0, "Remove", key);
                cx.mark(format!("holiday-remove:{}", h.id), x, y, w, 52.0);
                if tapped || cx.tap(x, y, w, 52.0) {
                    // The sheet closes so the snackbar, with its Undo, can show.
                    out.holiday_removed = Some((h.id, h.start, h.end));
                    l.sheet = None;
                }
                y += 52.0;
            }
            if !d.holidays.is_empty() {
                y += 10.0;
            }
            // A new one: its first day and its length, each stepped with − and +.
            let lab = ty::lab_m().size_to(12.0);
            let step = |cx: &mut Ctx, y: f32, label: &str, value: &str, mark: &str| -> i64 {
                cx.c.text(&upper(label), x + 8.0, y + (44.0 - lab.lh()) / 2.0, lab);
                cx.c.text(value, x + 88.0, y + (44.0 - ty::t_m().lh()) / 2.0, ty::t_m());
                let mut moved = 0;
                for (dx, by, word) in [(w - 100.0, -1i64, "minus"), (w - 48.0, 1, "plus")] {
                    cx.c.outline(x + dx, y, 44.0, 44.0, t::KEY_R, t::HAIR, t::outline());
                    cx.c.text(if by < 0 { "−" } else { "+" }, x + dx + 22.0, y + (44.0 - ty::t_l().lh()) / 2.0, ty::t_l().center());
                    cx.mark(format!("{mark}:{word}"), x + dx, y, 44.0, 44.0);
                    if cx.tap(x + dx, y, 44.0, 44.0) {
                        moved = by;
                    }
                }
                moved
            };
            let mut from = from;
            let mut days = days;
            let df = step(cx, y, "From", &day_words_in(from, from, d.today), "holiday-from");
            if df != 0 {
                from = from.checked_add(jiff::Span::new().days(df)).unwrap_or(from).max(d.today);
            }
            y += 52.0;
            let dd = step(cx, y, "Days", &days.to_string(), "holiday-days");
            days = (days + dd).clamp(1, relay_gym::avex::HOLIDAY_MAX_DAYS);
            y += 56.0;
            let to = from.checked_add(jiff::Span::new().days(days - 1)).unwrap_or(from);
            y += cx.c.para(&format!("To {}. No reminder comes on these days, and the coach reads them as a break, not missed training.", day_words_in(to, from, d.today)), x + 8.0, y, w - 16.0, cap, 3);
            if Sheet::Holidays(from, days) != sh {
                l.sheet = Some(Sheet::Holidays(from, days));
            }
            save_words = "Add the holiday";
            save = Some(Cmd::AddHoliday(from, to));
        }
    }
    if let Some(e) = &l.error {
        y += cx.c.para(e, x + 8.0, y, w - 16.0, ty::b_m().color(t::accent()), 2) + 14.0;
    }
    y += 10.0;
    if l.sheet.as_ref().is_some_and(|s| !s.is_list()) {
        let (kw, alt) = match &second {
            Some(_) => ((w - 8.0) / 2.0, true),
            None => (w, false),
        };
        let (kh, tapped) = kit::light(cx, x, y, kw, save_words);
        cx.mark("sheet-save", x, y, kw, kh);
        if alt {
            let (x2, y2) = (x + kw + 8.0, y);
            let (_, t2) = kit::outlined(cx, x2, y2, kw, second.unwrap_or_default());
            cx.mark("sheet-rebuild", x2, y2, kw, kh);
            if t2 {
                cx.focus.blur();
                if let Some(r) = rebuild.clone() {
                    l.confirm = Some(Confirm::Rebuild(r.0, r.1, r.2, r.3));
                    l.sheet = None;
                }
            }
        }
        if tapped {
            cx.focus.blur();
            let sheet = l.sheet.clone();
            match sheet {
                Some(Sheet::Week(days)) if days.iter().filter(|d| **d).count() == s.day_names.len() => {
                    out.cmds.push(Cmd::MoveDays(days));
                    l.sheet = None;
                }
                Some(Sheet::Week(_)) | Some(Sheet::Length(_)) | Some(Sheet::Goal(..)) => match rebuild {
                    Some(r) if r.0.iter().any(|d| *d) => {
                        l.confirm = Some(Confirm::Rebuild(r.0, r.1, r.2, r.3));
                        l.sheet = None;
                    }
                    Some(_) => l.error = Some("Pick at least one day.".into()),
                    None => l.sheet = None,
                },
                Some(Sheet::Cardio) => {
                    let v = typed.get(CARDIO_FIELD).cloned().unwrap_or_else(|| if s.cardio_goal.1 { s.cardio_goal.0.to_string() } else { String::new() });
                    match read_opt(&v, "A weekly goal", 10, 1500) {
                        Ok(m) => {
                            out.cmds.push(Cmd::Setting(SettingEdit::CardioGoal(m)));
                            l.sheet = None;
                        }
                        Err(e) => l.error = Some(e),
                    }
                }
                Some(Sheet::Body) => {
                    let a = typed.get(AGE_FIELD).cloned().unwrap_or_else(|| s.age.map(|a| a.to_string()).unwrap_or_default());
                    let h = typed.get(HR_FIELD).cloned().unwrap_or_else(|| s.max_hr.map(|a| a.to_string()).unwrap_or_default());
                    match (read_opt(&a, "An age", 13, 100), read_opt(&h, "A max heart rate", 120, 230)) {
                        (Ok(a), Ok(h)) => {
                            out.cmds.push(Cmd::Setting(SettingEdit::Age(a)));
                            out.cmds.push(Cmd::Setting(SettingEdit::MaxHr(h)));
                            l.sheet = None;
                        }
                        (Err(e), _) | (_, Err(e)) => l.error = Some(e),
                    }
                }
                Some(Sheet::LeaveOut(picked, days)) => {
                    out.cmds.extend(leave_out_cmds(&s.skips, d.skip_back, d.today, picked, days));
                    l.sheet = None;
                }
                Some(Sheet::Reminder(p)) => {
                    out.cmds.push(Cmd::Setting(SettingEdit::ReminderHour(p.hour)));
                    out.cmds.push(Cmd::Setting(SettingEdit::QuietHours(p.quiet.is_some())));
                    out.cmds.push(Cmd::Setting(SettingEdit::Reminder(p.enabled)));
                    l.sheet = None;
                }
                _ => {
                    if let Some(c) = save.take() {
                        out.cmds.push(c);
                    }
                    l.sheet = None;
                }
            }
            if l.sheet.is_none() {
                typed.clear();
            }
        }
    }
    if l.sheet.is_some() && crate::workout::sheet_out(cx, top) {
        l.sheet = None;
        l.error = None;
        typed.clear();
        cx.focus.blur();
    }
}

/// The confirm over the page: a rebuild naming what it replaces, or the import's "Replace
/// everything".
pub fn confirm(cx: &mut Ctx, d: &ProfileData, l: &mut Local, bottom: f32, out: &mut Out) {
    let Some(c) = l.confirm.clone() else { return };
    let (title, body, key) = match &c {
        Confirm::Rebuild(days, g, e, m) => {
            let n = days.iter().filter(|d| **d).count();
            let what = and_list(&d.settings.day_names);
            (
                "Build a new program?".to_string(),
                format!(
                    "A {n}-day program for {}, {}, {}, replaces {}. Your workouts, records and photos stay.",
                    goal_word(g).to_lowercase(),
                    exp_word(e).to_lowercase(),
                    m.map_or("any length".to_string(), |m| format!("about {m} minutes")),
                    if what.is_empty() { "the program".into() } else { what },
                ),
                "Rebuild",
            )
        }
        Confirm::Import if l.connected => (
            "Replace everything?".to_string(),
            "Import from Avex replaces every workout, setting, photo and the program in Avex RS with the backup's. The store as it is now is copied beside it first. Then your server's copy is replaced by this phone's at the next sync; a copy of the old one is kept there.".to_string(),
            "Replace everything",
        ),
        Confirm::Import => (
            "Replace everything?".to_string(),
            "Import from Avex replaces every workout, setting, photo and the program in Avex RS with the backup's. The store as it is now is copied beside it first.".to_string(),
            "Replace everything",
        ),
        Confirm::Clear(k, n) => {
            let title = clear_title(*k);
            let what = match k {
                ClearKind::Workouts => format!("Every workout ({n}) goes, with its sets, rests and records."),
                ClearKind::Cardio => format!("Every cardio session ({n}) goes."),
                ClearKind::Body => "Every weigh-in, body measurement and check-in goes.".to_string(),
                ClearKind::Photos => format!("Every progress photo ({n}) goes; the files are removed a day later."),
                ClearKind::Coach => "The coach's record goes: every change it made and every weekly pass. Your program stays as it is now.".to_string(),
                ClearKind::Lessons => "Which lessons you opened and finished is forgotten; they read as new.".to_string(),
            };
            let there = if l.connected { " Your server's copy loses them too at the next sync." } else { "" };
            (title.to_string(), format!("{what}{there} A copy of the store is kept on this phone first."), if *k == ClearKind::Lessons { "Forget" } else { "Delete" })
        }
        Confirm::Erase => (
            "Erase everything?".to_string(),
            format!(
                "Every workout, cardio session, weigh-in, setting and the program go, and Avex RS starts again from its first page. A copy of the store is kept on this phone first; photo files stay in the app's folder.{}",
                if l.connected { " This phone disconnects from your server, whose copy stays as it is." } else { "" }
            ),
            "Erase everything",
        ),
        Confirm::Disconnect => (
            "Disconnect from your server?".to_string(),
            "This phone stops syncing and forgets where it stood. Your workouts stay on this phone, and your server's copy stays as it is.".to_string(),
            "Disconnect",
        ),
    };
    let dw = WIDTH - 48.0;
    let ts = ty::h_s().size_to(24.0);
    let bs = ty::b_m().size_to(15.0).color(t::MUTED);
    let bh = cx.c.para_h(&body, dw - 48.0, bs, 6);
    let h = 24.0 + ts.lh() + 14.0 + bh + 20.0 + 48.0 + 12.0;
    let y0 = crate::workout::dialog_frame(cx, h, bottom, 1.0);
    let mut y = y0 + 24.0;
    cx.c.text(&title, 48.0, y, ts);
    y += ts.lh() + 14.0;
    y += cx.c.para(&body, 48.0, y, dw - 48.0, bs, 6) + 20.0;
    let (left, yes) = crate::workout::end_key(cx, 24.0 + dw - 12.0, y, key);
    let (_, no) = cancel_key(cx, left - 4.0, y);
    let _ = crate::workout::outside(cx, [24.0, y0, dw, h]);
    if yes {
        l.confirm = None;
        match c {
            Confirm::Rebuild(a, b, cc, m) => out.rebuild = Some((a, b, cc, m)),
            Confirm::Import => out.import = true,
            Confirm::Disconnect => out.sync = Some(SyncAct::Disconnect),
            Confirm::Clear(k, n) => out.clear = Some((k, n)),
            Confirm::Erase => out.erase = true,
        }
    } else if no {
        l.confirm = None;
    }
}

/// A confirm's Cancel, at the left of its act and in ink: only the act that cannot be taken back
/// is red. The workout's text key otherwise (13 mono, a 48-unit target). Returns its left edge and
/// the tap.
fn cancel_key(cx: &mut Ctx, right: f32, y: f32) -> (f32, bool) {
    let ks = ty::lab_l().size_to(13.0).track(0.8).face(crate::draw::Weight::MonoMedium).color(t::INK);
    let kw = cx.c.measure("Cancel", ks) + 24.0;
    let x = right - kw;
    cx.c.text("Cancel", x + kw / 2.0, y + (48.0 - ks.lh()) / 2.0, ks.center());
    cx.mark("Cancel", x, y, kw, 48.0);
    (x, cx.tap(x, y, kw, 48.0))
}

#[cfg(test)]
mod tests {
    #[test]
    fn an_export_of_one_reads_in_the_singular() {
        assert_eq!(super::plural(1, "workout"), "1 workout");
        assert_eq!(super::plural(0, "session"), "0 sessions");
        assert_eq!(super::plural(12, "weigh-in"), "12 weigh-ins");
    }
}

#[cfg(test)]
mod holiday_words_tests {
    use super::*;
    use jiff::civil::date;

    #[test]
    fn a_holidays_year_is_said_only_when_it_is_needed() {
        let today = date(2026, 12, 3);
        assert_eq!(range_words(date(2026, 12, 24), date(2027, 1, 2), today), "Dec 24 to Jan 2", "into next January from this year");
        assert_eq!(range_words(date(2026, 12, 1), date(2027, 2, 28), today), "Dec 1 to Feb 28");
        assert_eq!(range_words(date(2027, 12, 1), date(2027, 12, 8), today), "Dec 1 to Dec 8 2027");
        assert_eq!(range_words(date(2027, 3, 1), date(2027, 3, 8), today), "Mar 1 to Mar 8 2027");
        assert_eq!(range_words(date(2027, 12, 20), date(2028, 1, 4), today), "Dec 20 2027 to Jan 4 2028");
        assert_eq!(day_words_in(date(2027, 1, 2), date(2026, 12, 24), today), "Sat Jan 2");
        assert_eq!(day_words_in(date(2027, 12, 1), date(2027, 12, 1), today), "Wed Dec 1 2027");
    }
}

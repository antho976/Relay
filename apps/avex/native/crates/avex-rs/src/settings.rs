//! Settings (RS_SPEC 6; Relay design 48, "profile--settings"): one page, each row its live value,
//! each change in its own small sheet or, for an on/off, on the row itself. What survives of the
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
use relay_gym::avex::{SettingEdit, EXPERIENCE, GOALS};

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
}

#[derive(Clone, Debug, PartialEq)]
pub enum Confirm {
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

/// The page. Returns its height.
#[allow(clippy::too_many_arguments)]
pub fn page(cx: &mut Ctx, d: Option<&ProfileData>, l: &mut Local, phone: Option<Phone>, health: Option<&relay_gym::health::Access>, server: Option<&crate::sync::View>, notice: Option<&str>, out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    y += open::BAR_H + 26.0;
    let ts = open::ty::title().size_to(42.0);
    cx.c.text("Settings", X, y, ts);
    y += ts.lh() + 6.0;
    cx.c.text(&upper(&format!("Avex RS {VERSION}")), X, y, ty::lab_s());
    y += ty::lab_m().lh() + 10.0;
    if let Some(n) = notice {
        y += cx.c.para(n, X, y, W, ty::b_m().color(t::accent()), 3) + 4.0;
    }
    y += 26.0;
    let Some(d) = d else {
        cx.c.text("Reading the settings…", X, y, ty::b_m().color(t::MUTED));
        return y + 40.0;
    };
    let hs = ty::lab_l();
    let ns = ty::t_m().size_to(15.5);
    let vs = ty::lab_s();
    for (group, rs) in rows(d, phone, health) {
        cx.c.text(&upper(group), X, y, hs);
        y += hs.lh() + 16.0;
        for (name, value) in rs {
            let tappable = !matches!(name, "Store" | "Export for Relay") && !(matches!(name, "Notifications" | "Alarms") && phone.is_none_or(|p| match name {
                "Notifications" => p.notifications,
                _ => p.exact_alarms,
            })) && !(name == "Health Connect" && health.is_none_or(|h| !h.available));
            let rh = ns.lh() + 4.0 + vs.lh() + 17.0;
            if tappable && cx.pressed(X - 12.0, y - 10.0, W + 24.0, rh) {
                cx.c.rect(X - 12.0, y - 10.0, W + 24.0, rh, t::KEY_R, t::WASH);
            }
            // As drawn: no chevrons. A row that opens nothing has its name quieter.
            cx.c.text(name, X, y, if tappable { ns } else { ns.color(t::MUTED) });
            cx.c.text_fit(&upper(&value), X, y + ns.lh() + 4.0, W, vs);
            if tappable {
                let key = name.to_lowercase().replace(' ', "-");
                cx.mark(format!("set:{key}"), X - 12.0, y - 10.0, W + 24.0, rh);
                if cx.tap(X - 12.0, y - 10.0, W + 24.0, rh) {
                    l.error = None;
                    if name == "Health Connect" {
                        out.health = Some(health.is_some_and(|h| h.granted.is_empty()));
                    } else {
                        open_row(name, d, l, out);
                    }
                }
            }
            y += rh;
        }
        y += 22.0;
    }
    if let Some(v) = server {
        y = server_section(cx, v, y, l, out);
    }
    y + 20.0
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
    cx.c.text(&upper("Your server"), X, y, hs);
    y += hs.lh() + 16.0;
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
        "Effort" => l.sheet = Some(Sheet::Effort),
        "Rest" => l.sheet = Some(Sheet::Rest(s.rest_compound, s.rest_isolation)),
        "Rest alert" => out.cmds.push(Cmd::Setting(SettingEdit::RestAlert(!s.rest_alert))),
        "Warm-up" => out.cmds.push(Cmd::Setting(SettingEdit::Warmup(!s.warmup_on))),
        "Weekly goal" => l.sheet = Some(Sheet::Cardio),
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
    if on {
        cx.c.rect(x, y, w, h, t::KEY_R, t::accent_wash());
    }
    cx.c.outline(x, y, w, h, t::KEY_R, t::HAIR, if on { t::accent() } else { t::outline() });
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
    };
    let err_h = if l.error.is_some() { 44.0 } else { 0.0 };
    let h = 22.0 + hs.lh() + 16.0 + body_h + err_h + 70.0 + 24.0;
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
                cx.c.rect(dx, y, dw, 44.0, t::KEY_R, if on { t::accent() } else { t::tile() });
                cx.c.text(LETTERS[i], dx + dw / 2.0, y + (44.0 - ty::t_m().lh()) / 2.0, ty::t_m().center().color(if on { t::ON_ACCENT_LARGE } else { t::MUTED }));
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
                second = Some("Build a new program");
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
                "Only on a training day you have not trained yet, naming the day's workout. Never on a rest day or a holiday."
            };
            y += cx.c.para(note, x + 8.0, y, w - 16.0, cap, 3);
            y = y.max(top + 22.0 + hs.lh() + 16.0 + 230.0 - 10.0);
            if Sheet::Reminder(p) != sh {
                l.sheet = Some(Sheet::Reminder(p));
            }
            save = Some(Cmd::Setting(SettingEdit::Reminder(p.enabled)));
        }
    }
    if let Some(e) = &l.error {
        y += cx.c.para(e, x + 8.0, y, w - 16.0, ty::b_m().color(t::accent()), 2) + 14.0;
    }
    y += 10.0;
    let effort = matches!(l.sheet, Some(Sheet::Effort));
    if !effort && l.sheet.is_some() {
        let (kw, alt) = match &second {
            Some(_) => ((w - 8.0) / 2.0, true),
            None => (w, false),
        };
        let (_, tapped) = kit::light(cx, x, y, kw, save_words);
        cx.mark("sheet-save", x, y, kw, 50.0);
        if alt {
            let (_, t2) = kit::outlined(cx, x + kw + 8.0, y, kw, second.unwrap_or_default());
            cx.mark("sheet-rebuild", x + kw + 8.0, y, kw, 50.0);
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
    if l.sheet.is_some() && crate::workout::outside(cx, [0.0, top, WIDTH, 3000.0]) {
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
    let (_, no) = crate::workout::end_key(cx, left - 4.0, y, "Cancel");
    let _ = crate::workout::outside(cx, [24.0, y0, dw, h]);
    if yes {
        l.confirm = None;
        match c {
            Confirm::Rebuild(a, b, cc, m) => out.rebuild = Some((a, b, cc, m)),
            Confirm::Import => out.import = true,
            Confirm::Disconnect => out.sync = Some(SyncAct::Disconnect),
        }
    } else if no {
        l.confirm = None;
    }
}

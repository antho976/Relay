//! The Cardio tab (RS_SPEC 4; Relay design 48, "cardio--cardio" and "cardio--cardio-progress",
//! with the old app's heat from design 52, "Cardio · mix"): Week (this week's minutes against the
//! goal, the day bars, the sessions with their pace and BEST tags, the red key) and Progress (a
//! type's pace over twelve weeks with a dot on each session, its bests with NEW tags, the aerobic
//! base, the minutes a week as red columns against the goal). What the coach planned is not on the
//! page: [`planned_feed`] words it for the notifications feed. Everything comes from
//! [`today::CardioData`], read by the store's worker; the words are made here, by pure functions
//! the tests read.

use relay_gym::avex::{CardioProgress, CardioWeek, PlannedCardio, PlannedState};
use relay_gym::cardio::plan::Structure;
use relay_gym::cardio::{self as rc, CardioEntry, CardioType};

use crate::draw::{Canvas, WIDTH};
use crate::kit::{self, Col, Ctx};
use crate::open;
use crate::theme::{self as t, ty, upper};
use crate::today::{self, CardioData, MONTHS, SHORT};

/// The page's state while the tab is open.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Local {
    pub lens: Lens,
    /// The Progress lens's type, by code (the most-logged when none was picked).
    pub kind: Option<String>,
    /// The type list under the Progress lens's name is open.
    pub kinds_open: bool,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Lens {
    #[default]
    Week,
    Progress,
}

/// What a tap on the page asked for.
#[derive(Clone, Debug, PartialEq)]
pub enum Act {
    /// The log sheet, against this planned session or none.
    Log(Option<Box<PlannedCardio>>),
    /// A logged session's sheet.
    Open(i64),
    /// The log sheet set to a type and its minutes (the ways in before a first session).
    Idea(CardioType, i32),
    /// History, on its Cardio lens.
    History,
}

// ── Words ────────────────────────────────────────────────────────────────────

/// A type's name ("Treadmill", "HIIT"); a code Kotlin made up by hand reads as Other.
pub fn type_name(code: &str) -> String { CardioType::from_code(code).name().to_string() }

/// A session's line: "30 min · 2.9 mi · 10:20 /mi", a ride's speed ("45 min · 12.1 mi · 16.1 mph"),
/// a rest day's reason ("Rest day · sore").
pub fn session_line(e: &CardioEntry) -> String {
    if e.kind == "rest" {
        return match rc::RestReason::from_code(e.rest_reason.as_deref()) {
            Some(r) => format!("Rest day · {}", r.name().to_lowercase()),
            None => "Rest day".into(),
        };
    }
    let mut parts = vec![format!("{} min", e.duration_min)];
    if let Some(km) = e.distance_km.filter(|k| *k > 0.0) {
        parts.push(rc::format_miles(km));
        if let Some(f) = figure(e) {
            parts.push(f);
        }
    }
    parts.join(" · ")
}

/// A session's pace ("10:20 /mi") or a ride's speed ("16.1 mph"), when it logged a distance.
pub fn figure(e: &CardioEntry) -> Option<String> {
    if rc::reads_as_speed(&e.kind) {
        return rc::speed_per_hour(e.duration_min, e.distance_km, true).map(|s| format!("{} mph", rc::fmt1(s)));
    }
    rc::pace_per_unit(e.duration_min, e.distance_km, true).map(|p| format!("{p} /mi"))
}

/// "Nov 30 to Dec 6", or "Dec 7 to 13" inside one month (Kotlin `weekRangeLabel`).
pub fn week_range(monday: jiff::civil::Date) -> String {
    let sunday = monday.checked_add(jiff::Span::new().days(6)).unwrap_or(monday);
    let m = |d: jiff::civil::Date| MONTHS[d.month() as usize - 1];
    if monday.month() == sunday.month() {
        format!("{} {} to {}", m(monday), monday.day(), sunday.day())
    } else {
        format!("{} {} to {} {}", m(monday), monday.day(), m(sunday), sunday.day())
    }
}

/// The distance against last week to the same weekday (Kotlin `distanceVsLast`), in miles: up or
/// down and by how much ("0.4 mi"), `None` when they round to the same tenth.
pub fn distance_vs_last(this_km: f64, last_km: f64) -> Option<(bool, String)> {
    let d = rc::km_to_mi(this_km) - rc::km_to_mi(last_km);
    let tenth = (d.abs() * 10.0).round() / 10.0;
    (tenth > 0.0).then(|| (d > 0.0, format!("{} mi", rc::fmt1(tenth))))
}

/// The meter's caption (Kotlin `weekMeterCaption`, shortened): "105 min to go", "150 reached".
pub fn meter_caption(minutes: i32, target: i32) -> String {
    if minutes >= target { format!("{target} reached") } else { format!("{} min to go", target - minutes) }
}

/// A planned session's title: "30 min easy", "Intervals, 8 × 1 min", "15 min easy finisher".
pub fn planned_title(p: &PlannedCardio) -> String {
    let r = &p.prescription;
    if r.structure == Structure::Intervals {
        format!("Intervals, {} × 1 min", r.intervals)
    } else if p.finisher {
        format!("{} min easy finisher", r.minutes)
    } else {
        format!("{} min {}", r.minutes, r.effort_word)
    }
}

/// Its line: the zone in bpm when zones are known, else the zone in words.
pub fn planned_line(p: &PlannedCardio) -> String {
    let r = &p.prescription;
    if r.structure == Structure::Intervals {
        return match r.zone_band {
            Some((lo, hi)) => format!("Zone 4 · {lo} to {hi} bpm, a day clear of legs"),
            None => format!("Zone 4, a day clear of legs · {} min with warm-up", r.total_minutes()),
        };
    }
    let band = r.zone_band.map(|(lo, hi)| format!("Zone 2 · {lo} to {hi} bpm"));
    match (p.finisher, band) {
        (true, Some(b)) => format!("After lifting · {b}"),
        (true, None) => "After lifting, at a pace you could talk at".into(),
        (false, Some(b)) => b,
        (false, None) => "Zone 2: you can still talk in sentences".into(),
    }
}

/// The week's finishers in one line: "Plus 15 min easy after lifting on Mon and Thu · 1 done".
pub fn finisher_line(fin: &[&PlannedCardio]) -> String {
    let days: Vec<&str> = fin.iter().map(|p| SHORT[p.weekday]).collect();
    let days = match days.as_slice() {
        [one] => one.to_string(),
        [rest @ .., last] => format!("{} and {last}", rest.join(", ")),
        [] => String::new(),
    };
    let mins: Vec<i32> = fin.iter().map(|p| p.prescription.minutes).collect();
    let m = if mins.iter().all(|m| *m == mins[0]) { format!("{} min", mins[0]) } else { "a few minutes".into() };
    let done = fin.iter().filter(|p| p.state == PlannedState::Done).count();
    let tail = if done == fin.len() { " · all done".to_string() } else if done > 0 { format!(" · {done} done") } else { String::new() };
    format!("Plus {m} easy after lifting on {days}{tail}")
}

/// Its tag at the right: what it is, or how it went.
pub fn planned_tag(p: &PlannedCardio) -> &'static str {
    match p.state {
        PlannedState::Done => "Done",
        PlannedState::Missed => "Missed",
        _ if p.prescription.structure == Structure::Intervals => "Hard",
        _ if p.finisher => "Finisher",
        _ => "Steady",
    }
}

/// One planned session, worded. The coach's plan left the Cardio page for the notifications feed
/// (Relay design 52, "Cardio · mix"); the feed draws these.
#[derive(Clone, Debug, PartialEq)]
pub struct PlannedNotice {
    /// "Wed 2".
    pub day: String,
    /// "30 min easy", "Intervals, 8 × 1 min".
    pub title: String,
    /// "Zone 2 · 128 to 140 bpm".
    pub line: String,
    /// "Steady", "Hard", "Done", "Missed".
    pub tag: &'static str,
    /// The plan itself: `Act::Log(Some(plan))` logs against it, `plan.logged` opens what was.
    pub plan: PlannedCardio,
}

/// The week's planned cardio, worded for the feed.
#[derive(Clone, Debug, PartialEq)]
pub struct PlannedFeed {
    /// "2 to come", "All done".
    pub heading: String,
    /// The cardio days (finishers are in `finishers`), Monday first.
    pub rows: Vec<PlannedNotice>,
    /// The finishers after lifting, in one line ("Plus 15 min easy after lifting on Mon and Thu").
    pub finishers: Option<String>,
}

/// What the coach planned this week, worded for the notifications feed; `None` when nothing is
/// planned (no schedule, or cardio taken out of the plan).
pub fn planned_feed(w: &CardioWeek) -> Option<PlannedFeed> {
    if w.planned.is_empty() {
        return None;
    }
    let open_n = w.planned.iter().filter(|p| matches!(p.state, PlannedState::Today | PlannedState::ToCome)).count();
    let rows = w.planned.iter().filter(|p| !p.finisher).map(|p| PlannedNotice {
        day: format!("{} {}", SHORT[p.weekday], p.date.day()),
        title: planned_title(p),
        line: planned_line(p),
        tag: planned_tag(p),
        plan: p.clone(),
    }).collect();
    let fin: Vec<&PlannedCardio> = w.planned.iter().filter(|p| p.finisher).collect();
    Some(PlannedFeed {
        heading: if open_n == 0 { "All done".into() } else { format!("{open_n} to come") },
        rows,
        finishers: (!fin.is_empty()).then(|| finisher_line(&fin)),
    })
}

/// A session row's line under its type: "30 min · 2.9 mi" (the pace stands at the right), a rest
/// day's reason.
pub fn session_summary(e: &CardioEntry) -> String {
    if e.kind == "rest" {
        return session_line(e);
    }
    match e.distance_km.filter(|k| *k > 0.0) {
        Some(km) => format!("{} min · {}", e.duration_min, rc::format_miles(km)),
        None => format!("{} min", e.duration_min),
    }
}

/// A row's figure at the right, split for the type: ("10:20", "/mi"), ("14.1", "mph").
pub fn figure_parts(e: &CardioEntry) -> Option<(String, &'static str)> {
    if rc::reads_as_speed(&e.kind) {
        return rc::speed_per_hour(e.duration_min, e.distance_km, true).map(|s| (rc::fmt1(s), "mph"));
    }
    rc::pace_per_unit(e.duration_min, e.distance_km, true).map(|p| (p, "/mi"))
}

/// The word over a row's day number: the weekday inside this week, else the month, so "28" is
/// never ambiguous (Kotlin `CardioSessionRow`).
pub fn day_word(d: jiff::civil::Date, today: jiff::civil::Date) -> &'static str {
    let monday = |d: jiff::civil::Date| d.checked_sub(jiff::Span::new().days(today::weekday(d) as i64)).unwrap_or(d);
    if monday(d) == monday(today) && d <= today { SHORT[today::weekday(d)] } else { MONTHS[d.month() as usize - 1] }
}

/// The Week lens's sessions, newest first: the whole week (rest days too), topped up from the
/// latest sessions to three, as the old app's list read.
pub fn session_rows(d: &CardioData) -> Vec<&CardioEntry> {
    let mut v: Vec<&CardioEntry> = d.week.entries.iter().collect();
    for e in &d.recent {
        if v.len() >= 3 {
            break;
        }
        if !v.iter().any(|x| x.id == e.id) {
            v.push(e);
        }
    }
    v.sort_by_key(|e| std::cmp::Reverse((e.date, e.id)));
    v
}

/// Whether a session holds its type's best (the fastest or the longest): the row's BEST tag.
pub fn holds_best(e: &CardioEntry, progress: &[CardioProgress]) -> bool {
    progress.iter().find(|p| p.kind == e.kind).and_then(|p| p.bests.as_ref())
        .is_some_and(|b| [&b.fastest, &b.longest].iter().any(|x| x.as_ref().is_some_and(|x| x.id == e.id)))
}

/// The three ways in before a first session (Kotlin `CardioFirstIdeas`): the type, its minutes,
/// why.
pub const IDEAS: [(CardioType, i32, &str); 3] = [
    (CardioType::Walk, 20, "The easiest way in"),
    (CardioType::Run, 25, "Easy pace, you can still talk"),
    (CardioType::Cycle, 30, "Outside or on a bike at the gym"),
];

/// The weeks that reached the goal among `weekly`, and the caption under the columns.
pub fn weeks_caption(weekly: &[i32], goal: i32) -> (usize, String) {
    let n = weekly.iter().filter(|m| **m >= goal).count();
    let running = weekly.last().is_some_and(|m| *m < goal);
    let words = match (n, running) {
        (0, _) => format!("No week reached {goal} yet"),
        (_, true) => format!("Red weeks reached {goal} · this week still running"),
        (_, false) => format!("Red weeks reached {goal}"),
    };
    (n, words)
}

/// The figure the Progress lens leads with: the newest session's pace ("9:31", "/mi") or speed.
pub fn lead(p: &CardioProgress) -> Option<(String, &'static str)> {
    let w = p.window.as_ref()?;
    let v = w.points.last()?.1;
    Some(if w.speed { (rc::fmt1(v), "mph") } else { (rc::format_pace_sec(v as i32), "/mi") })
}

/// The newest session against the earliest month in the window it is not in: "0:09 faster than
/// October" (a pace), "1.2 mph faster than October" (a ride). `(better, words)`.
pub fn against_month(p: &CardioProgress, tz: &jiff::tz::TimeZone) -> Option<(bool, String)> {
    let w = p.window.as_ref()?;
    let (at, last) = *w.points.last()?;
    let month = |ms: i64| { let d = today::date_of(ms, tz); (d.year(), d.month()) };
    let first = month(w.points.first()?.0);
    if first == month(at) { return None; }
    let then: Vec<f64> = w.points.iter().filter(|p| month(p.0) == first).map(|p| p.1).collect();
    let avg = then.iter().sum::<f64>() / then.len() as f64;
    let name = jiff::civil::Date::new(first.0, first.1, 1).map(|d| full_month(d.month())).unwrap_or_default();
    if w.speed {
        let d = last - avg;
        if (d * 10.0).round() == 0.0 { return Some((true, format!("Level with {name}"))); }
        Some((d > 0.0, format!("{} mph {} than {name}", rc::fmt1(d.abs()), if d > 0.0 { "faster" } else { "slower" })))
    } else {
        let d = (last - avg).round() as i32;
        if d == 0 { return Some((true, format!("Level with {name}"))); }
        Some((d < 0, format!("{} {} than {name}", rc::format_pace_sec(d.abs()), if d < 0 { "faster" } else { "slower" })))
    }
}

fn full_month(m: i8) -> &'static str {
    ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"][m as usize - 1]
}

/// "Nov 12".
fn day_month(ms: i64, tz: &jiff::tz::TimeZone) -> String { today::short_date(ms, tz) }

// ── The page ─────────────────────────────────────────────────────────────────

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;
/// The title's top (the history glyph's centre is 61).
const TITLE_TOP: f32 = 92.0;
const BARS_H: f32 = 46.0;

/// The tab. Returns its height and what was tapped.
pub fn page(cx: &mut Ctx, d: Option<&CardioData>, l: &mut Local, tz: &jiff::tz::TimeZone) -> (f32, Option<Act>) {
    let mut act = None;
    if open::bar_icon(cx, "history", "cardio-history", WIDTH - open::ICON_IN, 61.0) {
        act = Some(Act::History);
    }
    let mut col = Col::page(TITLE_TOP);
    col.text(cx.c, "Cardio", ty::display().size_to(37.0));
    col.gap(22.0);
    let (th, hit) = open::tabs(cx, X, col.y, &["Week", "Progress"], l.lens as usize, "cardio-lens");
    if let Some(i) = hit {
        l.lens = [Lens::Week, Lens::Progress][i];
        l.kinds_open = false;
    }
    col.take(th);
    col.gap(22.0);
    let Some(d) = d else {
        col.para(cx.c, "Reading your cardio…", ty::b_m().color(t::MUTED), 1);
        return (col.y + 24.0, act);
    };
    let a = match l.lens {
        Lens::Week => week(cx, &mut col, d, tz),
        Lens::Progress => progress(cx, &mut col, d, l, tz),
    };
    (col.y + 32.0, a.or(act))
}

fn heading(c: &mut Canvas, col: &mut Col, left: &str, right: &str) {
    col.pair(c, &upper(left), ty::lab_l().size_to(14.0).color(t::INK), &upper(right), ty::lab_m().size_to(12.0));
}

/// A label over a serif figure with its unit, and a line under it. Returns the column's bottom.
#[allow(clippy::too_many_arguments)]
fn stat(c: &mut Canvas, x: f32, y: f32, label: &str, figure: &str, unit: &str, under: Option<(&str, crate::draw::Rgba)>, big: crate::draw::Text) -> f32 {
    let ls = ty::lab_m().size_to(12.0);
    c.text(&upper(label), x, y, ls);
    let fy = y + ls.lh() + 4.0;
    let fw = c.text(figure, x, fy, big);
    if !unit.is_empty() {
        let us = ty::b_m().size_to(14.0).color(t::MUTED);
        c.text(unit, x + fw + 6.0, fy + c.baseline(big) - c.baseline(us), us);
    }
    let mut bottom = fy + big.lh();
    if let Some((u, col)) = under {
        c.text(&upper(u), x, bottom + 6.0, ty::lab_m().size_to(12.0).color(col));
        bottom += 6.0 + ls.lh();
    }
    bottom
}

fn week(cx: &mut Ctx, col: &mut Col, d: &CardioData, tz: &jiff::tz::TimeZone) -> Option<Act> {
    let mut act = None;
    let w = &d.week;
    let a = &w.aggregate;
    heading(cx.c, col, "This week", &w.monday.map(week_range).unwrap_or_default());
    col.gap(14.0);
    // Minutes against the goal, distance against last week, days and the week streak.
    let top = col.y;
    let big = ty::display().size_to(40.0);
    let cols = [X, X + 97.0, X + 188.0];
    let ls = ty::lab_m().size_to(12.0);
    cx.c.text(&upper("Minutes"), cols[0], top, ls);
    let fy = top + ls.lh() + 4.0;
    let fw = cx.c.text(&a.minutes.to_string(), cols[0], fy, big);
    let us = ty::b_m().size_to(14.0).color(t::MUTED);
    cx.c.text(&format!("of {}", w.target), cols[0] + fw + 6.0, fy + cx.c.baseline(big) - cx.c.baseline(us), us);
    let vs = distance_vs_last(a.distance_km, w.last_week_km);
    let b1 = stat(cx.c, cols[1], top, "Distance", &rc::miles_number(a.distance_km), "mi", None, big);
    if let Some((up, words)) = &vs {
        let y = b1 + 6.0;
        // Up is the accent; down is said, quietly.
        let c = if *up { t::accent() } else { t::CAP };
        cx.c.icon(if *up { "arrow-up" } else { "arrow-down" }, cols[1] + 6.0, y + ls.lh() / 2.0, 12.0, c);
        cx.c.text(&upper(words), cols[1] + 18.0, y, ls.color(c));
    }
    let streak = (w.week_streak > 0).then(|| format!("{} wk streak", w.week_streak));
    let b2 = stat(cx.c, cols[2], top, "Days", &a.days.to_string(), "", streak.as_deref().map(|s| (s, t::CAP)), big);
    col.y = b1.max(b2) + 6.0 + ls.lh();
    col.gap(24.0);
    // The day bars.
    let bars_top = col.take(BARS_H);
    let max = a.per_day_minutes.iter().copied().max().unwrap_or(0).max(30) as f32;
    for (i, m) in a.per_day_minutes.iter().enumerate() {
        let cxx = X + 24.5 + 49.0 * i as f32;
        if *m > 0 {
            let h = (BARS_H * *m as f32 / max).max(4.0);
            cx.c.rect(cxx - 13.5, bars_top + BARS_H - h, 27.0, h, 3.0, t::accent());
        } else {
            // A day with nothing keeps its place: a stub on the base line.
            cx.c.rect(cxx - 13.5, bars_top + BARS_H - 2.0, 27.0, 2.0, 1.0, t::track());
        }
        cx.c.text(today::LETTERS[i], cxx, bars_top + BARS_H + 8.0, ty::lab_m().size_to(11.0).center());
    }
    col.gap(8.0 + ty::lab_m().lh() + 12.0);
    // The meter toward the week's target.
    let my = col.take(4.0);
    cx.c.rect(X, my, W, 4.0, 2.0, t::track());
    let frac = if w.target > 0 { (a.minutes as f32 / w.target as f32).min(1.0) } else { 0.0 };
    if frac > 0.0 {
        cx.c.rect(X, my, (W * frac).max(4.0), 4.0, 2.0, t::accent());
    }
    col.gap(10.0);
    col.text(cx.c, &upper(&meter_caption(a.minutes, w.target)), ty::lab_m().size_to(11.0));
    col.gap(30.0);
    // The sessions (the coach's plan went to the notifications feed: `planned_feed`).
    let rows = session_rows(d);
    let hy = col.y;
    let hs = ty::lab_l().size_to(14.0).color(t::INK);
    cx.c.text(&upper("Sessions"), X, hy, hs);
    if !rows.is_empty() {
        let ls = ty::lab_m().size_to(12.0).color(t::accent());
        let words = upper("View all");
        let ww = cx.c.measure(&words, ls);
        let ax = X + W - 12.0;
        cx.c.text(&words, ax - 10.0 - ww, hy + (hs.lh() - ls.lh()) / 2.0, ls);
        cx.c.icon("arrow-right", ax, hy + hs.lh() / 2.0, 13.0, t::accent());
        cx.mark("cardio-view-all", ax - 10.0 - ww - 8.0, hy - 12.0, ww + 30.0, hs.lh() + 24.0);
        if cx.tap(ax - 10.0 - ww - 8.0, hy - 12.0, ww + 30.0 + t::PAD, hs.lh() + 24.0) {
            act = Some(Act::History);
        }
    }
    col.take(hs.lh());
    col.gap(8.0);
    for e in &rows {
        if let Some(a) = session_row(cx, col, e, d, tz) {
            act = Some(a);
        }
    }
    if rows.is_empty() {
        // Before a first session: three ways in, each opening the sheet set to it.
        col.gap(8.0);
        for (k, min, why) in IDEAS {
            let y0 = col.y;
            let tt = ty::t_s();
            let ln = ty::b_s().color(t::MUTED);
            let h = tt.lh() + 3.0 + ln.lh();
            cx.c.text(&format!("{} · {min} min", k.name()), X, y0, tt);
            cx.c.text(why, X, y0 + tt.lh() + 3.0, ln);
            cx.c.icon("chevron-right", X + W - 8.0, y0 + h / 2.0, 16.0, t::CAP);
            let name = format!("idea:{}", k.code());
            cx.mark(name, X, y0 - 9.0, W, h + 18.0);
            if cx.tap(X - t::PAD, y0 - 9.0, W + 2.0 * t::PAD, h + 18.0) {
                act = Some(Act::Idea(k, min));
            }
            col.y = y0 + h;
            col.gap(18.0);
        }
    }
    // The one key: red, dark words, a plus at its right.
    col.gap(22.0);
    let (kh, tapped) = log_key(cx, X, col.y, W);
    cx.mark("log-cardio", X, col.y, W, kh);
    col.take(kh);
    if tapped {
        let today = w.planned.iter().find(|p| p.state == PlannedState::Today).cloned().map(Box::new);
        act = Some(Act::Log(today));
    }
    act
}

/// One session: the day over its number in serif, the type (a BEST tag when it holds its type's
/// best) over "30 min · 2.9 mi", the pace or speed in serif at the right with its unit muted.
fn session_row(cx: &mut Ctx, col: &mut Col, e: &CardioEntry, d: &CardioData, tz: &jiff::tz::TimeZone) -> Option<Act> {
    let y0 = col.y + 9.0;
    let tt = ty::t_s();
    let ln = ty::b_s().color(t::MUTED);
    let ws = ty::lab_s();
    let dn = ty::h_s();
    let h = (tt.lh() + 3.0 + ln.lh()).max(ws.lh() + 1.0 + dn.lh());
    let date = today::date_of(e.date, tz);
    let dx = X + 17.0;
    let dt = y0 + (h - ws.lh() - 1.0 - dn.lh()) / 2.0;
    cx.c.text(&upper(day_word(date, d.today)), dx, dt, ws.center());
    cx.c.text(&date.day().to_string(), dx, dt + ws.lh() + 1.0, dn.center());
    let mx = X + 34.0 + 14.0;
    let fig = figure_parts(e);
    let (fs, us) = (ty::h_s().size_to(20.0), ty::b_s().color(t::MUTED));
    let fw = fig.as_ref().map_or(0.0, |(v, u)| cx.c.measure(v, fs) + 5.0 + cx.c.measure(u, us));
    let mw = W - 48.0 - fw - 12.0;
    let my = y0 + (h - tt.lh() - 3.0 - ln.lh()) / 2.0;
    let nw = cx.c.text_fit(&type_name(&e.kind), mx, my, mw, tt);
    if holds_best(e, &d.progress) {
        tag(cx.c, mx + nw + 8.0, my + (tt.lh() - tag_h()) / 2.0, "Best");
    }
    cx.c.text_fit(&session_summary(e), mx, my + tt.lh() + 3.0, mw, ln);
    if let Some((v, u)) = &fig {
        let uw = cx.c.measure(u, us);
        let fy = y0 + (h - fs.lh()) / 2.0;
        cx.c.text(u, X + W, fy + cx.c.baseline(fs) - cx.c.baseline(us), us.right());
        cx.c.text(v, X + W - uw - 5.0, fy, fs.right());
    }
    let top = col.y;
    col.y = y0 + h + 9.0;
    cx.mark(format!("logged:{}", e.id), X, top, W, col.y - top);
    cx.tap(X - t::PAD, top, W + 2.0 * t::PAD, col.y - top).then_some(Act::Open(e.id))
}

/// A filled red tag in dark mono capitals ("BEST", "NEW"), its top-left at (x, y). Returns its width.
pub fn tag(c: &mut Canvas, x: f32, y: f32, word: &str) -> f32 {
    let s = tag_style();
    let w = c.measure(&upper(word), s) + 10.0;
    c.rect(x, y, w, tag_h(), 3.0, t::accent());
    c.text(&upper(word), x + 5.0, y + 2.0, s);
    w
}

fn tag_style() -> crate::draw::Text { ty::lab_s().face(crate::draw::Weight::MonoMedium).track(0.8).color(t::on_accent()) }

fn tag_h() -> f32 { tag_style().lh() + 4.0 }

/// The page's one filled key: the accent, "Log cardio" semibold in dark ink at its left, a drawn
/// plus at its right. Returns its height and whether it was tapped.
fn log_key(cx: &mut Ctx, x: f32, y: f32, w: f32) -> (f32, bool) {
    let tt = ty::t_m().semi().color(t::on_accent());
    let h = tt.lh() + 2.0 * kit::KEY_PAD_Y;
    let body = if cx.pressed(x, y, w, h) { t::accent().mix(t::ground(), 0.14) } else { t::accent() };
    cx.c.rect(x, y, w, h, t::KEY_R, body);
    cx.c.text("Log cardio", x + 18.0, y + kit::KEY_PAD_Y, tt);
    let (pcx, pcy) = (x + w - 18.0 - 7.0, y + h / 2.0);
    cx.c.rect(pcx - 7.0, pcy - 0.9, 14.0, 1.8, 0.9, t::on_accent());
    cx.c.rect(pcx - 0.9, pcy - 7.0, 1.8, 14.0, 0.9, t::on_accent());
    (h, cx.tap(x, y, w, h))
}

fn progress(cx: &mut Ctx, col: &mut Col, d: &CardioData, l: &mut Local, tz: &jiff::tz::TimeZone) -> Option<Act> {
    let empty = d.progress.is_empty();
    let i = l.kind.as_ref().and_then(|k| d.progress.iter().position(|p| &p.kind == k)).unwrap_or(0);
    let p = d.progress.get(i);
    // The type, with its list.
    let name = p.map_or("Pace".to_string(), |p| type_name(&p.kind));
    let hs = ty::lab_l().size_to(14.0).color(t::INK);
    let right = match p.and_then(|p| p.window.as_ref()) {
        Some(w) => format!("{} · {}", if w.speed { "Speed" } else { "Pace" }, if w.all_time { "all time" } else { "12 weeks" }),
        None => "12 weeks".into(),
    };
    let y = col.y;
    col.pair(cx.c, &upper(&name), hs, &upper(&right), ty::lab_m().size_to(12.0));
    if d.progress.len() > 1 {
        let nw = cx.c.measure(&upper(&name), hs);
        cx.c.icon(if l.kinds_open { "chevron-up" } else { "chevron-down" }, X + nw + 14.0, y + hs.lh() / 2.0, 16.0, t::INK);
        cx.mark("cardio-kind", X - 8.0, y - 14.0, nw + 40.0, hs.lh() + 28.0);
        if cx.tap(X - 8.0, y - 14.0, nw + 40.0, hs.lh() + 28.0) {
            l.kinds_open = !l.kinds_open;
        }
    }
    if l.kinds_open {
        col.gap(10.0);
        for (j, q) in d.progress.iter().enumerate() {
            let yy = col.y;
            let s = ty::t_m().color(if j == i { t::accent() } else { t::MUTED });
            cx.c.text(&type_name(&q.kind), X + 4.0, yy + 8.0, s);
            cx.mark(format!("kind:{}", q.kind), X, yy, W, s.lh() + 16.0);
            if cx.tap(X, yy, W, s.lh() + 16.0) {
                l.kind = Some(q.kind.clone());
                l.kinds_open = false;
            }
            col.take(s.lh() + 16.0);
        }
    }
    col.gap(14.0);
    // The lead figure and its month.
    let big = open::ty::title().size_to(64.0);
    match p.and_then(lead) {
        Some((v, unit)) => {
            let fy = col.take(big.lh());
            let fw = cx.c.text(&v, X, fy, big);
            let us = ty::b_l().size_to(17.0).color(t::MUTED);
            cx.c.text(unit, X + fw + 8.0, fy + cx.c.baseline(big) - cx.c.baseline(us), us);
        }
        None => {
            col.text(cx.c, "None yet", ty::display().size_to(40.0).color(t::DIM));
            col.gap(8.0);
            let words = if p.is_some() { "Two sessions with a distance draw the line, week by week." }
                else { "Log a run, a walk or a treadmill session with its distance and its pace shows here, week by week." };
            col.para(cx.c, words, ty::b_m().size_to(14.0).color(t::MUTED), 3);
        }
    }
    if let Some((better, words)) = p.and_then(|p| against_month(p, tz)) {
        col.gap(8.0);
        let ls = ty::lab_m().size_to(12.0).color(if better { t::accent() } else { t::MUTED });
        let y = col.take(ls.lh());
        let pace_down = p.and_then(|p| p.window.as_ref()).is_some_and(|w| !w.speed) == better;
        cx.c.icon(if pace_down { "arrow-down" } else { "arrow-up" }, X + 5.0, y + ls.lh() / 2.0, 12.0, ls.color);
        cx.c.text(&upper(&words), X + 18.0, y, ls);
    }
    // The line through the sessions, a dot on each, the newest ringed and the best tagged; 12
    // weeks marked under it. With no line yet, its box drawn empty.
    col.gap(26.0);
    let ch = 72.0;
    let cy = col.take(ch);
    let (cx0, cw) = (X + 14.0, W - 28.0);
    let window = p.and_then(|p| p.window.as_ref());
    if let Some(w) = window {
        let span = (w.end_ms - w.start_ms).max(1) as f32;
        let (lo, hi) = w.points.iter().fold((f64::MAX, f64::MIN), |(a, b), p| (a.min(p.1), b.max(p.1)));
        let rng = (hi - lo).max(if w.speed { 0.5 } else { 10.0 });
        let mid = (hi + lo) / 2.0;
        // The value falls down the box: a faster pace (fewer seconds a mile) sits lower, as the
        // drawing has it; a faster ride (more miles an hour) higher. Kept inside 0.12 to 0.88 so
        // the dots and the tag stay in the box.
        let pts: Vec<(f32, f32)> = w.points.iter().map(|q| (((q.0 - w.start_ms) as f32 / span).clamp(0.0, 1.0),
            (0.5 + 0.76 * (mid - q.1) / rng) as f32)).collect();
        let smooth = open::smooth(&pts, 0.0, 1.0);
        let key = format!("pace:{}:{}:{}", p.map(|p| p.kind.as_str()).unwrap_or(""), w.points.len(), w.points.iter().map(|q| q.1 as i64 + q.0 / 1000).sum::<i64>());
        cx.c.stroke_path(&key, &smooth, cx0, cy, cw, ch, 2.0, t::accent());
        let at = |q: &(f32, f32)| (cx0 + q.0 * cw, cy + q.1 * ch);
        for q in &pts[..pts.len() - 1] {
            let (px, py) = at(q);
            cx.c.circle(px, py, 2.5, t::accent());
        }
        if let Some(q) = pts.last() {
            let (px, py) = at(q);
            cx.c.circle(px, py, 8.0, t::accent_wash());
            cx.c.circle(px, py, 4.5, t::accent());
        }
        // The best: the type's fastest, when it is on the line.
        let best_at = p.and_then(|p| p.bests.as_ref()).and_then(|b| b.fastest.as_ref())
            .and_then(|f| w.points.iter().position(|q| q.0 == f.date));
        if let Some(i) = best_at {
            let (px, py) = at(&pts[i]);
            let tw = tag_w(cx.c, "Best");
            let tx = (px - tw / 2.0).clamp(X, X + W - tw);
            // Above the dot when it sits low in the box, else under it.
            let ty_ = if pts[i].1 > 0.5 { py - 12.0 - tag_h() } else { py + 12.0 };
            // Cut out of the line, so the tag reads as a label and not a crossing.
            cx.c.rect(tx - 3.0, ty_ - 3.0, tw + 6.0, tag_h() + 6.0, 5.0, t::ground());
            tag(cx.c, tx, ty_, "Best");
        }
    } else {
        cx.c.dashed(cx0, cy + ch / 2.0, cx0 + cw, cy + ch / 2.0, 3.0, 4.0, 1.0, t::outline());
    }
    col.gap(14.0);
    let ty0 = col.take(ty::lab_s().lh());
    if window.is_none_or(|w| !w.all_time) {
        for k in 0..12 {
            let x = cx0 + cw * (k as f32 + 0.5) / 12.0;
            cx.c.text(&(k + 1).to_string(), x, ty0, ty::mono_s().color(if window.is_some() { t::CAP } else { t::DIM }).center());
        }
    } else if let Some(w) = window {
        cx.c.text(&upper(&day_month(w.start_ms, tz)), X, ty0, ty::lab_s());
        cx.c.text(&upper(&day_month(w.end_ms - 86_400_000, tz)), X + W, ty0, ty::lab_s().right());
    }
    // Bests.
    col.gap(40.0);
    heading(cx.c, col, &format!("Bests · {name}"), &match p { Some(p) if p.bests_this_month > 0 => format!("{} this month", p.bests_this_month), _ => String::new() });
    col.gap(20.0);
    let b = p.and_then(|p| p.bests.as_ref());
    let month = |ms: i64| { let d = today::date_of(ms, tz); (d.year(), d.month()) };
    let this_month = month(d.now);
    let fig = ty::display().size_to(29.0);
    let top = col.y;
    // Even thirds, so a date with its NEW tag fits under any of them.
    let xs = [X, X + 118.0, X + 236.0];
    let speed = p.is_some_and(|p| rc::reads_as_speed(&p.kind));
    let fastest = b.and_then(|b| b.fastest.as_ref());
    // Nothing yet reads as an honest zero in the figure's own shape, dimmed.
    let (fv, fu) = match fastest {
        Some(e) if speed => (rc::speed_per_hour(e.duration_min, e.distance_km, true).map_or("0.0".into(), rc::fmt1), "mph"),
        Some(e) => (rc::pace_per_unit(e.duration_min, e.distance_km, true).unwrap_or_else(|| "0:00".into()), "/mi"),
        None if speed => ("0.0".into(), "mph"),
        None => ("0:00".into(), "/mi"),
    };
    let dim = |on: bool| if on { fig } else { fig.color(t::DIM) };
    let b0 = best_stat(cx.c, xs[0], top, if speed { "Best speed" } else { "Best pace" }, &fv, fu, fastest.map(|e| (e.date, month(e.date) == this_month)), dim(fastest.is_some()), tz);
    let longest = b.and_then(|b| b.longest.as_ref());
    let b1 = best_stat(cx.c, xs[1], top, "Longest", &longest.and_then(|e| e.distance_km).map_or("0".into(), rc::miles_number), "mi",
        longest.map(|e| (e.date, month(e.date) == this_month)), dim(longest.is_some()), tz);
    let wk = b.and_then(|b| b.best_week_start_ms.map(|m| (b.best_week_km, m)));
    let b2 = best_stat(cx.c, xs[2], top, "Best week", &wk.map_or("0".into(), |(km, _)| rc::miles_number(km)), "mi", wk.map(|(_, m)| (m, false)),
        dim(wk.is_some()), tz);
    col.y = b0.max(b1).max(b2);
    // The aerobic base.
    col.gap(40.0);
    heading(cx.c, col, "Aerobic base", "Pace and resting HR");
    col.gap(14.0);
    let base = p.map(|p| p.base.clone()).unwrap_or(relay_gym::cardio::base::BaseRead {
        trend: relay_gym::cardio::base::Trend::Unknown, reading: "Not enough comparable sessions yet.".into(), confident: false });
    col.text(cx.c, base.trend.word(), ty::h_m().size_to(27.0).color(if base.trend == relay_gym::cardio::base::Trend::Unknown { t::DIM } else { t::INK }));
    col.gap(8.0);
    col.para(cx.c, &base.reading, ty::b_l().size_to(16.0).color(t::MUTED), 3);
    // Minutes a week, every type: red where the week reached the goal, this week a darker red
    // while it runs short, the figure over each column and its Monday under it.
    col.gap(36.0);
    let weekly = &d.weekly_minutes;
    let goal = d.week.goal;
    let total: i32 = weekly.iter().sum();
    let (_, caption) = weeks_caption(weekly, goal);
    heading(cx.c, col, "Minutes a week", &if total == 0 { "None in 12 weeks".into() } else { format!("goal {goal}") });
    col.gap(14.0);
    let vs = ty::lab_s().color(t::MUTED);
    let bh = 84.0;
    let by = col.take(vs.lh() + 4.0 + bh) + vs.lh() + 4.0;
    let max = weekly.iter().copied().max().unwrap_or(0).max(goal).max(1) as f32;
    let gy = by + bh - bh * goal as f32 / max;
    cx.c.dashed(X, gy, X + W, gy, 3.0, 3.0, 1.0, t::DIM);
    let n = weekly.len().max(1) as f32;
    let cw = W / n;
    let monday = d.today.checked_sub(jiff::Span::new().days(today::weekday(d.today) as i64)).unwrap_or(d.today);
    for (k, m) in weekly.iter().enumerate() {
        let h = (bh * *m as f32 / max).max(if *m > 0 { 3.0 } else { 1.0 });
        let last = k + 1 == weekly.len();
        let fill = if *m == 0 { t::track() } else if *m >= goal { t::accent() } else if last { t::accent().mix(t::ground(), 0.55) } else { t::BAR };
        let x = X + cw * k as f32;
        cx.c.rect(x + cw * 0.18, by + bh - h, cw * 0.64, h, 2.0, fill);
        if *m > 0 {
            // Cut out of the goal line where the figure crosses it.
            let fw = cx.c.measure(&m.to_string(), vs);
            let fy = by + bh - h - 4.0 - vs.lh();
            cx.c.rect(x + (cw - fw) / 2.0 - 2.0, fy, fw + 4.0, vs.lh(), 0.0, t::ground());
            cx.c.text(&m.to_string(), x + cw / 2.0, fy, vs.center());
        }
        let wk = monday.checked_sub(jiff::Span::new().days(7 * (weekly.len() - 1 - k) as i64)).unwrap_or(monday);
        cx.c.text(&wk.day().to_string(), x + cw / 2.0, by + bh + 8.0, ty::lab_s().center());
    }
    col.gap(8.0 + ty::lab_s().lh());
    if total > 0 {
        col.gap(10.0);
        col.text(cx.c, &upper(&caption), ty::lab_s());
    }
    if empty {
        col.gap(4.0);
    }
    None
}

/// The width a tag takes.
fn tag_w(c: &mut Canvas, word: &str) -> f32 { c.measure(&upper(word), tag_style()) + 10.0 }

/// A best: its label over the figure and unit, the date under it with a red NEW tag when it was
/// set this month. `when` is `(ms, new)`. Returns the column's bottom.
#[allow(clippy::too_many_arguments)]
fn best_stat(c: &mut Canvas, x: f32, y: f32, label: &str, figure: &str, unit: &str, when: Option<(i64, bool)>, big: crate::draw::Text, tz: &jiff::tz::TimeZone) -> f32 {
    let bottom = stat(c, x, y, label, figure, unit, None, big);
    let Some((ms, new)) = when else { return bottom };
    let ls = ty::lab_m().size_to(12.0);
    let dw = c.text(&upper(&day_month(ms, tz)), x, bottom + 6.0, ls);
    if new {
        tag(c, x + dw + 6.0, bottom + 6.0 + (ls.lh() - tag_h()) / 2.0, "New");
    }
    bottom + 6.0 + ls.lh()
}

//! The Cardio tab (RS_SPEC 4; Relay design 48, "cardio--cardio" and "cardio--cardio-progress"):
//! Week (this week's minutes against the goal, the day bars, what the coach planned and its state,
//! what was logged, the one key) and Progress (a type's pace over twelve weeks, its bests, the
//! aerobic base, the minutes a week). Everything comes from [`today::CardioData`], read by the
//! store's worker; the words are made here, by pure functions the tests read.

use relay_gym::avex::{CardioProgress, PlannedCardio, PlannedState};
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
        let c = if *up { t::ACCENT } else { t::CAP };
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
            cx.c.rect(cxx - 13.5, bars_top + BARS_H - h, 27.0, h, 3.0, t::ACCENT);
        }
        cx.c.text(today::LETTERS[i], cxx, bars_top + BARS_H + 8.0, ty::lab_m().size_to(11.0).center());
    }
    col.gap(8.0 + ty::lab_m().lh() + 12.0);
    // The meter toward the week's target.
    let my = col.take(4.0);
    cx.c.rect(X, my, W, 4.0, 2.0, t::TRACK);
    let frac = if w.target > 0 { (a.minutes as f32 / w.target as f32).min(1.0) } else { 0.0 };
    if frac > 0.0 {
        cx.c.rect(X, my, (W * frac).max(4.0), 4.0, 2.0, t::ACCENT);
    }
    col.gap(10.0);
    col.text(cx.c, &upper(&meter_caption(a.minutes, w.target)), ty::lab_m().size_to(11.0));
    col.gap(30.0);
    // What the coach planned.
    let open_n = w.planned.iter().filter(|p| matches!(p.state, PlannedState::Today | PlannedState::ToCome)).count();
    heading(cx.c, col, "Planned by the coach", &if w.planned.is_empty() { String::new() } else if open_n == 0 { "All done".into() } else { format!("{open_n} to come") });
    col.gap(16.0);
    if w.planned.is_empty() {
        col.para(cx.c, "No cardio is planned this week: the plan needs your lifting days on a schedule.", ty::b_m().size_to(14.0).color(t::MUTED), 2);
    }
    for p in w.planned.iter().filter(|p| !p.finisher) {
        let y0 = col.y;
        let wl = ty::lab_m().size_to(11.0);
        let dn = ty::h_s().size_to(24.0);
        let tt = ty::t_m().size_to(16.0);
        let ln = ty::b_m().size_to(13.0).color(t::MUTED);
        let h = (tt.lh() + 4.0 + ln.lh()).max(wl.lh() + dn.lh());
        let dim = p.state == PlannedState::Missed;
        cx.c.text(&upper(SHORT[p.weekday]), X, y0, wl.color(if p.state == PlannedState::Today { t::ACCENT } else { t::CAP }));
        cx.c.text(&p.date.day().to_string(), X, y0 + wl.lh(), dn.color(if dim { t::DIM } else { t::INK }));
        let tx = X + 44.0;
        let tag = planned_tag(p);
        let tagc = match p.state { PlannedState::Done => t::ACCENT, PlannedState::Missed => t::DIM, _ => t::MUTED };
        let tagw = cx.c.measure(&upper(tag), ty::lab_m().size_to(11.0)) + 12.0;
        cx.c.text_fit(&planned_title(p), tx, y0 + 2.0, W - 44.0 - tagw, tt.color(if dim { t::MUTED } else { t::INK }));
        cx.c.text_fit(&planned_line(p), tx, y0 + 2.0 + tt.lh() + 4.0, W - 44.0 - tagw, ln);
        if p.state == PlannedState::Done {
            cx.c.icon("check", X + W - tagw - 4.0, y0 + h / 2.0, 14.0, t::ACCENT);
        }
        cx.c.text(&upper(tag), X + W, y0 + (h - wl.lh()) / 2.0, ty::lab_m().size_to(11.0).color(tagc).right());
        cx.mark(format!("plan:{}", p.weekday), X, y0 - 8.0, W, h + 16.0);
        if cx.tap(X - t::PAD, y0 - 8.0, W + 2.0 * t::PAD, h + 16.0) {
            act = Some(match p.logged { Some(id) => Act::Open(id), None => Act::Log(Some(Box::new(p.clone()))) });
        }
        col.y = y0 + h;
        col.gap(16.0);
    }
    // The finishers after lifting, in one line: the next one owed logs against the plan.
    let fin: Vec<&PlannedCardio> = w.planned.iter().filter(|p| p.finisher).collect();
    if !fin.is_empty() {
        let ln = ty::b_m().size_to(13.0).color(t::MUTED);
        let words = finisher_line(&fin);
        let y0 = col.y;
        col.para(cx.c, &words, ln, 2);
        let hh = col.y - y0;
        cx.mark("plan:finisher", X, y0 - 6.0, W, hh + 12.0);
        let next = fin.iter().find(|p| matches!(p.state, PlannedState::Today | PlannedState::ToCome));
        if let Some(p) = next
            && cx.tap(X - t::PAD, y0 - 6.0, W + 2.0 * t::PAD, hh + 12.0)
        {
            act = Some(Act::Log(Some(Box::new((*p).clone()))));
        }
        col.gap(16.0);
    }
    // The one key, under the plan (the drawing's place).
    col.gap(10.0);
    let (kh, tapped) = kit::light(cx, X, col.y, W, "Log cardio");
    cx.mark("log-cardio", X, col.y, W, kh);
    col.take(kh);
    if tapped {
        let today = w.planned.iter().find(|p| p.state == PlannedState::Today).cloned().map(Box::new);
        act = Some(Act::Log(today));
    }
    col.gap(36.0);
    // What was logged this week.
    heading(cx.c, col, "Logged", &if w.entries.is_empty() { "None yet".to_string() } else { format!("{} this week", w.entries.len()) });
    col.gap(16.0);
    if w.entries.is_empty() {
        col.para(cx.c, "Nothing logged yet this week. A session you log lands here and fills the bars.", ty::b_m().size_to(14.0).color(t::MUTED), 2);
        col.gap(10.0);
    }
    for e in w.entries.iter().rev() {
        let y0 = col.y;
        let tt = ty::t_m();
        let ln = ty::b_m().size_to(13.0).color(t::MUTED);
        let wl = ty::lab_m().size_to(11.0);
        let h = tt.lh() + 2.0 + ln.lh();
        cx.c.text(&upper(SHORT[today::weekday(today::date_of(e.date, tz))]), X, y0 + 3.0, wl);
        cx.c.text_fit(&type_name(&e.kind), X + 44.0, y0, W - 80.0, tt);
        cx.c.text_fit(&session_line(e), X + 44.0, y0 + tt.lh() + 2.0, W - 80.0, ln);
        cx.c.icon("chevron-right", X + W - 8.0, y0 + h / 2.0, 16.0, t::CAP);
        cx.mark(format!("logged:{}", e.id), X, y0 - 7.0, W, h + 14.0);
        if cx.tap(X - t::PAD, y0 - 7.0, W + 2.0 * t::PAD, h + 14.0) {
            act = Some(Act::Open(e.id));
        }
        col.y = y0 + h;
        col.gap(16.0);
    }
    act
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
            let s = ty::t_m().color(if j == i { t::ACCENT } else { t::MUTED });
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
            col.para(cx.c, "Log a run, a walk or a treadmill session with its distance and its pace shows here, week by week.", ty::b_m().size_to(14.0).color(t::MUTED), 3);
        }
    }
    if let Some((better, words)) = p.and_then(|p| against_month(p, tz)) {
        col.gap(8.0);
        let ls = ty::lab_m().size_to(12.0).color(if better { t::ACCENT } else { t::MUTED });
        let y = col.take(ls.lh());
        let pace_down = p.and_then(|p| p.window.as_ref()).is_some_and(|w| !w.speed) == better;
        cx.c.icon(if pace_down { "arrow-down" } else { "arrow-up" }, X + 5.0, y + ls.lh() / 2.0, 12.0, ls.color);
        cx.c.text(&upper(&words), X + 18.0, y, ls);
    }
    // The line through the sessions, 12 weeks marked under it.
    if let Some(w) = p.and_then(|p| p.window.as_ref()) {
        col.gap(26.0);
        let ch = 64.0;
        let cy = col.take(ch);
        let span = (w.end_ms - w.start_ms).max(1) as f32;
        let (lo, hi) = w.points.iter().fold((f64::MAX, f64::MIN), |(a, b), p| (a.min(p.1), b.max(p.1)));
        let rng = (hi - lo).max(if w.speed { 0.5 } else { 10.0 });
        let mid = (hi + lo) / 2.0;
        // The value falls down the box: a faster pace (fewer seconds a mile) sits lower, as the
        // drawing has it; a faster ride (more miles an hour) higher.
        let pts: Vec<(f32, f32)> = w.points.iter().map(|q| (((q.0 - w.start_ms) as f32 / span).clamp(0.0, 1.0),
            (0.5 + (mid - q.1) / rng) as f32)).collect();
        let smooth = open::smooth(&pts, 0.0, 1.0);
        let key = format!("pace:{}:{}:{}", p.map(|p| p.kind.as_str()).unwrap_or(""), w.points.len(), w.points.iter().map(|q| q.1 as i64 + q.0 / 1000).sum::<i64>());
        cx.c.stroke_path(&key, &smooth, X + 14.0, cy, W - 28.0, ch, 2.0, t::ACCENT);
        col.gap(18.0);
        let ty0 = col.take(ty::lab_s().lh());
        if !w.all_time {
            for k in 0..12 {
                let x = X + 14.0 + (W - 28.0) * (k as f32 + 0.5) / 12.0;
                cx.c.text(&(k + 1).to_string(), x, ty0, ty::mono_s().color(t::CAP).center());
            }
        } else {
            cx.c.text(&upper(&day_month(w.start_ms, tz)), X, ty0, ty::lab_s());
            cx.c.text(&upper(&day_month(w.end_ms - 86_400_000, tz)), X + W, ty0, ty::lab_s().right());
        }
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
    let xs = [X, X + 111.0, X + 194.0];
    let speed = p.is_some_and(|p| rc::reads_as_speed(&p.kind));
    let fastest = b.and_then(|b| b.fastest.as_ref());
    let (fv, fu) = match fastest {
        Some(e) if speed => (rc::speed_per_hour(e.duration_min, e.distance_km, true).map_or("—".into(), rc::fmt1), "mph"),
        Some(e) => (rc::pace_per_unit(e.duration_min, e.distance_km, true).unwrap_or_else(|| "—".into()), "/mi"),
        None => ("—".into(), ""),
    };
    let new = |e: &CardioEntry| month(e.date) == this_month;
    let under = |e: Option<&CardioEntry>| -> Option<(String, crate::draw::Rgba)> {
        e.map(|e| if new(e) { (format!("{} · new", day_month(e.date, tz)), t::ACCENT) } else { (day_month(e.date, tz), t::CAP) })
    };
    let u0 = under(fastest);
    let b0 = stat(cx.c, xs[0], top, if speed { "Best speed" } else { "Best pace" }, &fv, fu, u0.as_ref().map(|(s, c)| (s.as_str(), *c)), fig);
    let longest = b.and_then(|b| b.longest.as_ref());
    let u1 = under(longest);
    let b1 = stat(cx.c, xs[1], top, "Longest", &longest.and_then(|e| e.distance_km).map_or("—".into(), rc::miles_number), if longest.is_some() { "mi" } else { "" },
        u1.as_ref().map(|(s, c)| (s.as_str(), *c)), fig);
    let wk = b.and_then(|b| b.best_week_start_ms.map(|m| (b.best_week_km, m)));
    let u2 = wk.map(|(_, m)| (day_month(m, tz), t::CAP));
    let b2 = stat(cx.c, xs[2], top, "Best week", &wk.map_or("—".into(), |(km, _)| rc::miles_number(km)), if wk.is_some() { "mi" } else { "" },
        u2.as_ref().map(|(s, c)| (s.as_str(), *c)), fig);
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
    // Minutes a week.
    if let Some(p) = p.or(d.progress.first()) {
        col.gap(36.0);
        let total: i32 = p.weekly_minutes.iter().sum();
        heading(cx.c, col, "Minutes a week", &if total == 0 { "None in 12 weeks".into() } else { format!("goal {}", d.week.goal) });
        col.gap(18.0);
        let bh = 40.0;
        let by = col.take(bh);
        let max = p.weekly_minutes.iter().copied().max().unwrap_or(0).max(d.week.goal).max(1) as f32;
        let gy = by + bh - bh * d.week.goal as f32 / max;
        cx.c.dashed(X, gy, X + W, gy, 3.0, 3.0, 1.0, t::OUTLINE);
        let n = p.weekly_minutes.len().max(1) as f32;
        let cw = W / n;
        for (k, m) in p.weekly_minutes.iter().enumerate() {
            let h = (bh * *m as f32 / max).max(if *m > 0 { 3.0 } else { 1.0 });
            let last = k + 1 == p.weekly_minutes.len();
            cx.c.rect(X + cw * k as f32 + cw * 0.2, by + bh - h, cw * 0.6, h, 2.0, if *m == 0 { t::TRACK } else if last { t::ACCENT } else { t::BAR });
        }
    } else if empty {
        col.gap(4.0);
    }
    None
}

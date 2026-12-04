//! One cardio session's page (Kotlin `CardioSessionDetailSheet`, 286-392, in design 52's style):
//! the date and the type as the title, BEST when it holds the type's best, Time / Distance / Pace
//! (a ride's Speed) each with how it sits against the type's other sessions ("Longest yet", "Your
//! usual", "↑ 5 vs usual"), the effort, zone and conditions, the note, then Edit (the log sheet,
//! as before) and Delete (gone at once, Undo on the snackbar). A rest day shows its reason.
//!
//! Every tap on a logged session opens this first: Cardio's list, Train's Recent, the feed,
//! History's cardio rows and Profile's calendar. Left out of Kotlin's page: the standing strips,
//! the watch's heart rate and route, and the day's steps (RS reads none of them per session).

use jiff::tz::TimeZone;
use relay_gym::cardio::{self as rc, CardioEntry};

use crate::draw::WIDTH;
use crate::kit::{self, Ctx};
use crate::open::{self, ty};
use crate::store::CardioPage;
use crate::theme as t;
use crate::today;
use crate::ui::Scroll;

#[derive(Debug)]
pub struct Local {
    pub id: i64,
    /// The worker's answer: `None` until it comes, `Some(None)` when the session is gone.
    pub page: Option<Option<Box<CardioPage>>>,
    pub scroll: Scroll,
    /// Where Back goes.
    pub from: crate::app::Page,
}

impl Local {
    pub fn new(id: i64, from: crate::app::Page) -> Local {
        Local { id, page: None, scroll: Scroll::default(), from }
    }
}

#[derive(Default, Debug)]
pub struct Out {
    pub back: bool,
    /// Edit: the log sheet over the page.
    pub edit: Option<Box<CardioEntry>>,
    /// Delete: gone, with Undo.
    pub delete: Option<(i64, String)>,
}

// ── Readings (Kotlin `CardioReadings.kt`) ─────────────────────────────────────

fn median_i(mut v: Vec<i32>) -> Option<i32> {
    if v.len() < 2 {
        return None;
    }
    v.sort_unstable();
    let n = v.len();
    Some(if n % 2 == 1 { v[n / 2] } else { ((v[n / 2 - 1] + v[n / 2]) as f64 / 2.0).round() as i32 })
}

fn km(e: &CardioEntry) -> Option<f64> {
    e.distance_km.filter(|k| *k > 0.0)
}

/// The median minutes of the type's other sessions, with two of them at least.
pub fn usual_minutes(others: &[CardioEntry]) -> Option<i32> {
    median_i(others.iter().filter(|o| o.duration_min > 0).map(|o| o.duration_min).collect())
}

/// The median distance (km) of the type's other sessions that logged one, with two at least.
pub fn usual_km(others: &[CardioEntry]) -> Option<f64> {
    let mut d: Vec<f64> = others.iter().filter_map(km).collect();
    if d.len() < 2 {
        return None;
    }
    d.sort_by(f64::total_cmp);
    let n = d.len();
    Some(if n % 2 == 1 { d[n / 2] } else { (d[n / 2 - 1] + d[n / 2]) / 2.0 })
}

/// How many weeks this distance has stood (Kotlin `longestInWeeks`): back to the latest earlier
/// session at least as long; `u32::MAX` when none ever was (the longest yet); `None` when it is not
/// the longest of even the last two weeks, or nothing earlier logged a distance.
pub fn longest_in_weeks(e: &CardioEntry, others: &[CardioEntry], tz: &TimeZone) -> Option<u32> {
    let mine = km(e)?;
    let earlier: Vec<&CardioEntry> = others.iter().filter(|o| o.date < e.date).collect();
    if !earlier.iter().any(|o| km(o).is_some()) {
        return None;
    }
    let Some(beaten) = earlier.iter().filter(|o| o.distance_km.unwrap_or(0.0) >= mine).max_by_key(|o| o.date) else {
        return Some(u32::MAX);
    };
    let days = today::date_of(beaten.date, tz).until(today::date_of(e.date, tz)).ok()?.get_days();
    let weeks = (days / 7).max(0) as u32;
    (weeks >= 2).then_some(weeks)
}

/// Time against the usual: "↑ 5 vs usual" (moved), "Your usual".
pub fn time_change(e: &CardioEntry, others: &[CardioEntry]) -> Option<(String, bool)> {
    let u = usual_minutes(others)?;
    let d = e.duration_min - u;
    Some(match d {
        d if d > 0 => (format!("↑ {d} vs usual"), true),
        d if d < 0 => (format!("↓ {} vs usual", -d), true),
        _ => ("Your usual".into(), false),
    })
}

/// Distance against the type's history: "Longest yet", "Best in 6 wk", "↑ 0.3 vs usual" (miles),
/// "Your usual".
pub fn distance_change(e: &CardioEntry, others: &[CardioEntry], tz: &TimeZone) -> Option<(String, bool)> {
    let mine = km(e)?;
    match longest_in_weeks(e, others, tz) {
        Some(u32::MAX) => Some(("Longest yet".into(), true)),
        Some(w) => Some((format!("Best in {w} wk"), true)),
        None => {
            let u = usual_km(others)?;
            let d = rc::km_to_mi(mine) - rc::km_to_mi(u);
            let tenth = (d.abs() * 10.0).round() / 10.0;
            Some(if tenth == 0.0 {
                ("Your usual".into(), false)
            } else {
                (format!("{} {} vs usual", if d > 0.0 { "↑" } else { "↓" }, rc::fmt1(tenth)), true)
            })
        }
    }
}

/// Whether it holds the type's best: the longest, or the fastest pace, among the type's sessions
/// with a distance (with another to beat).
pub fn is_best(e: &CardioEntry, others: &[CardioEntry]) -> bool {
    let Some(mine) = km(e) else { return false };
    let paced: Vec<&CardioEntry> = others.iter().filter(|o| km(o).is_some() && o.duration_min > 0).collect();
    if paced.is_empty() || e.duration_min <= 0 {
        return false;
    }
    let longest = paced.iter().all(|o| o.distance_km.unwrap_or(0.0) < mine);
    let pace = |x: &CardioEntry| rc::pace_sec_per_km(x.duration_min, x.distance_km).unwrap_or(i32::MAX);
    let fastest = paced.iter().all(|o| pace(o) > pace(e));
    longest || fastest
}

/// The session's tags (Kotlin `sessionTags`): effort, zone, intervals, laps, incline, the climb, the
/// conditions.
pub fn tags(e: &CardioEntry) -> Vec<String> {
    let mut v = Vec::new();
    if let Some(x) = rc::Effort::from_code(e.effort.as_deref()) {
        v.push(x.name().to_string());
    }
    if let Some(z) = e.hr_zone.as_deref().filter(|z| !z.is_empty()) {
        v.push(format!("Zone {z}"));
    }
    if let Some(n) = e.interval_count.filter(|n| *n > 0) {
        v.push(format!("{n} intervals"));
    }
    if let Some(n) = e.laps.filter(|n| *n > 0) {
        v.push(format!("{n} laps"));
    }
    if let Some(p) = e.incline_pct.filter(|p| *p > 0.0) {
        v.push(format!("{}% incline", rc::fmt1(p).trim_end_matches(".0")));
    }
    if let Some(m) = e.elevation_m.filter(|m| *m > 0.0) {
        v.push(format!("{} ft gain", (m * 3.28084).round() as i64));
    }
    for c in rc::Condition::decode(e.conditions.as_deref()) {
        v.push(c.name().to_string());
    }
    v
}

/// "Sun Nov 29 · 11:00 am", with the year when it is not this one (Kotlin `sessionDateLine`).
pub fn date_line(ms: i64, today: jiff::civil::Date, tz: &TimeZone) -> String {
    let Ok(at) = jiff::Timestamp::from_millisecond(ms).map(|t| t.to_zoned(tz.clone())) else { return String::new() };
    let d = at.date();
    let mut day = format!("{} {} {}", today::SHORT[today::weekday(d)], today::MONTHS[d.month() as usize - 1], d.day());
    if d.year() != today.year() {
        day.push_str(&format!(", {}", d.year()));
    }
    format!("{day} · {}", crate::cardio_log::time_words(at.hour() as i32 * 60 + at.minute() as i32))
}

/// The date line and the title: "Sun Nov 29 · 11:00 am" over "Walk". A rest day is a day, not a
/// session at an hour: its date alone, over "Rest day".
pub fn heading(e: &CardioEntry, today: jiff::civil::Date, tz: &TimeZone) -> (String, String) {
    let when = date_line(e.date, today, tz);
    if e.kind == "rest" {
        let day = when.split(" · ").next().unwrap_or(&when).to_string();
        (day, "Rest day".into())
    } else {
        (when, crate::cardio::type_name(&e.kind))
    }
}

// ── The page ─────────────────────────────────────────────────────────────────

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;

/// The page. Returns its height.
pub fn page(cx: &mut Ctx, l: &mut Local, today: jiff::civil::Date, tz: &TimeZone, out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    y += open::BAR_H;
    let ms = ty::mono_xs();
    let p = match &l.page {
        None => return y,
        Some(None) => {
            y += 20.0;
            cx.c.text(&t::upper("Session not found. It may have been deleted."), X, y, ms);
            return y + ms.lh() + 56.0;
        }
        Some(Some(p)) => p.clone(),
    };
    let (e, others) = (&p.entry, &p.same);
    let rest = e.kind == "rest";
    y += 12.0;
    let (when, name) = heading(e, today, tz);
    cx.c.text(&t::upper(&when), X, y, ms);
    y += ms.lh() + 8.0;
    let ts = if name.chars().count() > 9 { ty::title_m().size_to(40.0) } else { ty::title_m() };
    let tw = cx.c.text(&name, X, y, ts);
    if !rest && is_best(e, others) {
        kit::tag(cx.c, X + tw + 10.0, y + (ts.lh() - kit::tag_h()) / 2.0, "Best");
        let bw = kit::tag_size(cx.c, "Best").0;
        cx.mark("tag:best", X + tw + 10.0, y, bw, ts.lh());
    }
    y += ts.lh();
    if rest {
        // Its reason under the title ("Sore"); none given, the title says it all.
        if let Some(r) = rc::RestReason::from_code(e.rest_reason.as_deref()) {
            y += 24.0;
            cx.c.text(r.name(), X, y, ty::body());
            y += ty::body().lh();
        }
    } else {
        y += 28.0;
        y = figures(cx, e, others, tz, y);
        let tags = tags(e);
        if !tags.is_empty() {
            y += 18.0;
            y += cx.c.para(&t::upper(&tags.join(" · ")), X, y, W, ms, 3);
        }
    }
    if let Some(note) = e.note.as_deref().map(str::trim).filter(|n| !n.is_empty()) {
        y += 40.0;
        cx.c.text("NOTE", X, y, ty::mono_s());
        y += ty::mono_s().lh() + 10.0;
        y += cx.c.para(note, X, y, W, ty::body(), 12);
    }
    // Edit (outlined) and Delete (quiet, in the accent): the page's two acts, side by side.
    y += 40.0;
    let ew = (W - 12.0) * 0.5;
    let (kh, edit) = kit::outlined(cx, X, y, ew, "Edit");
    cx.mark("edit", X, y, ew, kh);
    if edit {
        out.edit = Some(Box::new(e.clone()));
    }
    let ds = crate::theme::ty::t_m().semi().color(t::accent());
    let (_, del) = kit::quiet(cx, X + ew + 12.0, y + (kh - ds.lh()) / 2.0, ew, "Delete", ds);
    cx.mark("delete", X + ew + 12.0, y, ew, kh);
    if del {
        out.delete = Some((e.id, name));
    }
    y + kh + 56.0
}

/// A column: its label, figure, unit, and the change under it (moved or not).
type Reading<'a> = (&'a str, String, &'a str, Option<(String, bool)>);

/// Time, Distance and Pace (or Speed): label, figure with its unit, and the change under it.
fn figures(cx: &mut Ctx, e: &CardioEntry, others: &[CardioEntry], tz: &TimeZone, y: f32) -> f32 {
    let (ls, fs, cs) = (ty::mono_xs().color(t::CAP), ty::summary_figure(), ty::mono_xs());
    let us = ty::body_s();
    let speed = rc::reads_as_speed(&e.kind);
    let mut cols: Vec<Reading> = vec![("Time", e.duration_min.to_string(), "min", time_change(e, others))];
    if let Some(k) = km(e) {
        cols.push(("Distance", rc::miles_number(k), "mi", distance_change(e, others, tz)));
        if let Some((f, unit)) = crate::cardio::figure_parts(e) {
            cols.push((if speed { "Speed" } else { "Pace" }, f, unit, None));
        }
    }
    let cw = (W - 2.0 * 16.0) / 3.0;
    let mut bottom = y;
    for (i, (label, fig, unit, change)) in cols.iter().enumerate() {
        let x = X + i as f32 * (cw + 16.0);
        cx.c.text(&t::upper(label), x, y, ls);
        let fy = y + ls.lh() + 8.0;
        let fw = cx.c.text(fig, x, fy, fs);
        cx.c.text(unit, x + fw + 4.0, fy + cx.c.baseline(fs) - cx.c.baseline(us), us);
        let mut b = fy + fs.lh();
        if let Some((words, moved)) = change {
            b += 6.0;
            // One red on the page is BEST, and Delete its act: a reading that moved is ink.
            let c = if *moved { t::INK } else { t::CAP };
            b += cx.c.para(&t::upper(words), x, b, cw, cs.color(c), 2);
        }
        bottom = bottom.max(b);
    }
    bottom
}

#[cfg(test)]
mod tests {
    use super::*;

    fn run(id: i64, day: i64, min: i32, km: Option<f64>) -> CardioEntry {
        CardioEntry { id, date: day * 86_400_000, kind: "run".into(), duration_min: min, distance_km: km, ..Default::default() }
    }

    #[test]
    fn the_readings_sit_against_the_types_other_sessions_as_kotlin_reads_them() {
        let tz = TimeZone::UTC;
        let others = vec![run(1, 100, 30, Some(5.0)), run(2, 107, 30, Some(5.0)), run(3, 114, 40, Some(6.0))];
        // Longer than any before: Longest yet, and BEST.
        let e = run(9, 120, 30, Some(7.0));
        assert_eq!(distance_change(&e, &others, &tz), Some(("Longest yet".into(), true)));
        assert_eq!(time_change(&e, &others), Some(("Your usual".into(), false)));
        assert!(is_best(&e, &others));
        // Beaten three weeks ago (day 114 at 6 km), longer than since: Best in 3 wk.
        let e = run(9, 135, 45, Some(5.5));
        assert_eq!(distance_change(&e, &others, &tz), Some(("Best in 3 wk".into(), true)));
        assert_eq!(time_change(&e, &others), Some(("↑ 15 vs usual".into(), true)));
        // Shorter than the last: against the usual (5 km median), in miles.
        let e = run(9, 116, 20, Some(4.0));
        let (words, moved) = distance_change(&e, &others, &tz).unwrap();
        assert!(moved && words.starts_with("↓ 0.6"), "{words}");
        assert!(!is_best(&e, &others) || rc::pace_sec_per_km(20, Some(4.0)) < rc::pace_sec_per_km(30, Some(5.0)));
        // Fewer than two others: no usual. Nothing earlier with a distance: no "longest", the usual
        // instead (Kotlin falls through the same way); with neither, no line.
        assert_eq!(time_change(&e, &others[..1]), None);
        assert_eq!(distance_change(&run(9, 50, 20, Some(3.0)), &others, &tz), Some(("↓ 1.2 vs usual".into(), true)));
        assert_eq!(distance_change(&run(9, 50, 20, Some(3.0)), &others[..1], &tz), None);
    }

    #[test]
    fn tags_and_the_date_line_read_as_kotlins() {
        let e = CardioEntry {
            effort: Some("easy".into()),
            hr_zone: Some("2".into()),
            interval_count: Some(6),
            conditions: Some("hot".into()),
            ..run(1, 0, 30, None)
        };
        assert_eq!(tags(&e), ["Easy", "Zone 2", "6 intervals", "Hot"]);
        let tz = TimeZone::UTC;
        // 2026-11-29 11:00 UTC is a Sunday.
        let ms = jiff::civil::date(2026, 11, 29).at(11, 0, 0, 0).to_zoned(tz.clone()).unwrap().timestamp().as_millisecond();
        assert_eq!(date_line(ms, jiff::civil::date(2026, 11, 30), &tz), "Sun Nov 29 · 11:00 am");
        assert_eq!(date_line(ms, jiff::civil::date(2027, 1, 2), &tz), "Sun Nov 29, 2026 · 11:00 am");
        let today = jiff::civil::date(2026, 11, 30);
        let walk = CardioEntry { date: ms, kind: "walk".into(), ..Default::default() };
        assert_eq!(heading(&walk, today, &tz), ("Sun Nov 29 · 11:00 am".into(), "Walk".into()));
        let rest = CardioEntry { date: ms, kind: "rest".into(), ..Default::default() };
        assert_eq!(heading(&rest, today, &tz), ("Sun Nov 29".into(), "Rest day".into()), "a rest day: no hour, the title in sentence case");
    }
}

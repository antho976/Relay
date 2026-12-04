//! The coach on screen (RS_SPEC 1.3, 1.4, 3.1; Relay design 48, "train--coach*"): its words for a
//! change, the section on Train (the week's changes with Undo or the days left, the hold reason on
//! a week with none, the standing gear advice, the block's line and meter) and the Coach page,
//! pushed over the tabs, with its three lenses: This week, Record, Readings. Everything here words
//! what the worker read from the store ([`CoachData`]); no rule of the coach is worked out here.

use relay_gym::avex::{CoachChange, WeekReport};

use crate::draw::{Canvas, Rgba, WIDTH};
use crate::kit::{self, Col, Ctx};
use crate::open;
use crate::store::Cmd;
use crate::theme::{self as t, ty, upper};
use crate::today::{CoachData, MONTHS, SHORT, date_of};

/// The store refused an undo (`undo_coach_change` false), in its own words; `{}` is the change.
pub const REFUSED: &str =
    "{} was not undone: a newer change on it comes off first, or its slot has changed since.";
/// The store refused a put-back after an undo.
pub const NOT_REDONE: &str = "{} was not put back: its slot has changed since, or its week is over.";
/// A week whose pass has not run.
pub const NOT_RUN: &str = "The coach reads your week each time the app opens.";
/// The watch window, in days (the store's `watch::WINDOW_DAYS`).
pub const WATCH_DAYS: i64 = relay_gym::week::watch::WINDOW_DAYS;
/// The most changes a pass makes (RS_SPEC 1.3, 7).
const CAP: usize = 2;

const DAY_MS: i64 = 86_400_000;

// ── Words ────────────────────────────────────────────────────────────────

/// The lift's name as the library has it ("DB Lateral Raise").
fn lift(id: &str) -> String {
    relay_gym::library::by_id(id).map_or_else(|| id.to_string(), |d| d.name.to_string())
}

/// The slot as it was before the change (`undo_data`'s first slot).
fn before(c: &CoachChange) -> Option<serde_like::Slot> {
    serde_like::first_slot(c.undo_data.as_deref()?)
}

/// "12-15" as the drawing sets a range: "12–15".
fn range(s: &str) -> String {
    s.replace('-', "–")
}

/// The row's title on Train and the snackbar's subject: "Wide Lat Pulldown, one set added".
pub fn row_title(c: &CoachChange) -> String {
    let name = &c.target_name;
    match c.kind.as_str() {
        "volume_up" => format!("{name}, one set added"),
        "volume_down" => format!("{name}, one set fewer"),
        "band_up" => format!("{name}, range widened"),
        "rep_shift" => format!("{name}, new rep range"),
        "tempo" => format!("{name}, slower reps"),
        "swap" => format!("{name} swapped for {}", lift(c.payload.as_deref().unwrap_or_default())),
        "harder_variant" => format!("{name}, a harder version"),
        "deload" => "Deload week".into(),
        "revert" => format!("{}, put back", c.target_name),
        _ => c.summary.clone(),
    }
}

/// The kind in a word, for the Coach page's label: "VOLUME", "REPS".
fn kind_word(kind: &str) -> &'static str {
    match kind {
        "volume_up" | "volume_down" => "Volume",
        "band_up" | "rep_shift" => "Reps",
        "tempo" => "Tempo",
        "swap" | "harder_variant" => "Movement",
        "deload" => "Deload",
        "revert" => "Put back",
        "gear_advice" => "Gear",
        _ => "Change",
    }
}

/// The change as a figure: "3 → 4 sets", "12–15 → 15–20 reps", "3 second lowering".
pub fn figure(c: &CoachChange) -> String {
    let b = before(c);
    let payload = c.payload.clone().unwrap_or_default();
    match c.kind.as_str() {
        "volume_up" | "volume_down" => match b {
            Some(s) => {
                let n = if c.kind == "volume_up" { s.sets + 1 } else { (s.sets - 1).max(1) };
                format!("{} → {n} sets", s.sets)
            }
            None => c.summary.clone(),
        },
        "band_up" | "rep_shift" => match b {
            Some(s) => format!("{} → {} reps", range(&s.reps), range(&payload)),
            None => format!("{} reps", range(&payload)),
        },
        "tempo" => capital(&payload),
        "swap" | "harder_variant" => format!("{} → {}", c.target_name, lift(&payload)),
        "deload" => "Fewer sets this week".into(),
        "revert" => "As it was".into(),
        _ => c.summary.clone(),
    }
}

/// What it is now, for Train's line: "3 sets to 4.", "Now 15 to 20 reps."
fn detail(c: &CoachChange) -> String {
    let payload = c.payload.clone().unwrap_or_default();
    match c.kind.as_str() {
        "volume_up" | "volume_down" => match before(c) {
            Some(s) => {
                let n = if c.kind == "volume_up" { s.sets + 1 } else { (s.sets - 1).max(1) };
                format!("{} sets to {n}.", s.sets)
            }
            None => String::new(),
        },
        "band_up" | "rep_shift" => format!("Now {} reps.", payload.replace('-', " to ")),
        "tempo" => format!("Now with a {payload}."),
        "swap" | "harder_variant" => format!("Now {}.", lift(&payload)),
        "deload" => "Fewer sets, each a rep or two short.".into(),
        "revert" => "Back as it was.".into(),
        _ => String::new(),
    }
}

fn capital(s: &str) -> String {
    let mut c = s.chars();
    c.next().map(|f| f.to_uppercase().chain(c).collect()).unwrap_or_default()
}

/// The reading behind a change, as one sentence: the store's reason, capitalised, with its stop.
pub fn reading(c: &CoachChange) -> String {
    let r = c.reason.trim();
    let r = r.strip_prefix("Revert: ").unwrap_or(r);
    let mut s = capital(r);
    if !s.ends_with('.') && !s.is_empty() {
        s.push('.');
    }
    s
}

/// Train's line under a change: what it is now, then why.
pub fn row_line(c: &CoachChange) -> String {
    let d = detail(c);
    let r = short_reading(c);
    if d.is_empty() { r } else { format!("{d} {r}") }
}

/// The reading's first clause, for a row that has two lines: "DB Curl hasn't gained in 4
/// sessions at 10 lb." (the whole reading is on the Coach page).
pub fn short_reading(c: &CoachChange) -> String {
    let r = reading(c);
    let cut = r.find([',', ':', ';']).unwrap_or(r.len());
    let mut s = r[..cut].trim_end_matches('.').to_string();
    s.push('.');
    s
}

/// What sits at a row's right.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Trail {
    /// Not trained yet: it can still be undone before it is tried.
    Undo,
    /// Being watched: the days left of its 14.
    Days(i64),
    /// Settled, or undone: the outcome word.
    Word(&'static str),
    /// Nothing (a put-back is itself the outcome).
    None,
}

/// The outcome in the record's words: Held, On watch, Put back, Not followed.
pub fn outcome_word(c: &CoachChange) -> &'static str {
    if c.status == "reverted" {
        return "Put back";
    }
    match c.outcome.as_str() {
        "ok" => "Held",
        "failed" => "Put back",
        "not_followed" => "Not followed",
        _ => "On watch",
    }
}

/// A change still in its watch window.
pub fn watched(c: &CoachChange) -> bool {
    c.status == "applied" && c.outcome == "pending" && c.watch_until.is_some()
}

pub fn trail(c: &CoachChange, d: &CoachData) -> Trail {
    if c.kind == "revert" {
        return Trail::None;
    }
    if watched(c) {
        if d.tried.contains(&c.id) {
            Trail::Days(c.days_left(d.now).unwrap_or(0))
        } else {
            Trail::Undo
        }
    } else {
        Trail::Word(outcome_word(c))
    }
}

/// The day of the watch: "DAY 5 OF 14" (1 on the day it was applied).
pub fn watch_day(c: &CoachChange, now: i64) -> i64 {
    c.applied_at.map_or(1, |a| ((now - a) / DAY_MS + 1).clamp(1, WATCH_DAYS))
}

/// The changes Train lists: this week's, gear advice aside.
pub fn week_rows(d: &CoachData) -> Vec<&CoachChange> {
    d.week.iter().flat_map(|w| &w.changes).filter(|c| c.kind != "gear_advice").collect()
}

/// The count at the section's right: "2 changes", "No changes", "Not run".
pub fn count_words(d: &CoachData) -> String {
    let n = week_rows(d).len();
    match (d.week.is_some(), n) {
        (false, _) => "Not run".into(),
        (true, 0) => "No changes".into(),
        (true, 1) => "1 change".into(),
        (true, n) => format!("{n} changes"),
    }
}

/// A week with no change says why, in the pass's own words.
pub fn zero_line(d: &CoachData) -> String {
    match &d.week {
        None => NOT_RUN.into(),
        Some(w) => w.hold_reason.clone().unwrap_or_else(|| "Nothing needed changing this week.".into()),
    }
}

/// The block's line: ("Week 2 of 5", "Deload in 3 weeks").
pub fn block_words(d: &CoachData) -> Option<(String, String)> {
    let b = d.block.as_ref()?;
    let deload = d.block.as_ref().is_some_and(|b| b.deload_running || b.block.phase == relay_gym::progression::BlockPhase::Deload);
    let left = if deload { "Deload week".to_string() } else { format!("Week {} of {}", b.block.week_index, b.block.planned_weeks) };
    let right = match (deload, b.weeks_to_deload) {
        (true, _) => format!("Week {} of {}", b.block.planned_weeks, b.block.planned_weeks),
        (false, 0) | (false, 1) => "Deload next week".into(),
        (false, n) => format!("Deload in {n} weeks"),
    };
    Some((left, right))
}

/// The block's meter: done weeks in ink, this week in the accent, the rest on the track.
pub fn block_cells(d: &CoachData) -> Vec<Rgba> {
    let Some(b) = &d.block else { return Vec::new() };
    let n = b.block.planned_weeks.max(1);
    let at = if b.deload_running { n } else { b.block.week_index.clamp(1, n) };
    (1..=n).map(|i| if i < at { t::INK } else if i == at { t::ACCENT } else { t::TRACK }).collect()
}

/// The advice's headline and its one line: ("Buy 25 lb dumbbells", "Three lifts are past 20 reps
/// at 20 lb.").
pub fn advice_words(a: &relay_gym::coach::GearAdvice) -> (String, String) {
    let mut parts = a.text.splitn(2, ". ");
    let head = parts.next().unwrap_or_default().trim_end_matches('.').to_string();
    let rest = parts.next().unwrap_or_default();
    let line = rest.split(':').next().unwrap_or_default().trim().to_string();
    (head, if line.is_empty() { String::new() } else { format!("{line}.") })
}

// The parse of `undo_data`: a tiny reader of the one shape it has, through relay-gym's JSON value
// (the app takes no JSON crate of its own).
mod serde_like {
    pub struct Slot {
        pub sets: i64,
        pub reps: String,
    }
    pub fn first_slot(undo: &str) -> Option<Slot> {
        let v = relay_gym::avex::parse_json(undo)?;
        let s = v.get("slots")?.get(0)?;
        Some(Slot { sets: s.get("sets")?.as_i64()?, reps: s.get("reps")?.as_str()?.to_string() })
    }
}

/// The change's evidence series: each bout's estimated max, oldest first.
pub fn series(c: &CoachChange) -> Vec<f64> {
    c.evidence
        .get("series")
        .and_then(|s| s.as_array())
        .map(|a| a.iter().filter_map(|p| p.get("e1rm").and_then(|v| v.as_f64())).collect())
        .unwrap_or_default()
}

// ── Train's section ─────────────────────────────────────────────────────

/// What a tap in Train's coach section asked for.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum TrainAct {
    /// The section's header or a change's row: the Coach page.
    Open,
    Undo(i64),
    /// The gear advice's row: the Gear page.
    Gear,
}

const ROW_GAP: f32 = 18.0;

/// The coach section on Train: heading, the changes (or the hold reason), the gear advice, the
/// block. Returns what was tapped.
pub fn section(cx: &mut Ctx, col: &mut Col, d: &CoachData) -> Option<TrainAct> {
    let mut act = None;
    let top = col.y;
    col.pair(cx.c, &upper("Coach · this week"), ty::lab_l(), &upper(&count_words(d)), ty::lab_m());
    let hh = col.y - top;
    cx.mark("coach", col.x, top - 10.0, col.w, hh + 20.0);
    if cx.tap(col.x, top - 10.0, col.w, hh + 20.0) {
        act = Some(TrainAct::Open);
    }
    col.gap(16.0);
    let rows = week_rows(d);
    if rows.is_empty() {
        let y0 = col.y;
        col.para(cx.c, &zero_line(d), ty::b_m().size_to(13.0).color(t::MUTED), 3);
        if cx.tap(col.x, y0, col.w, col.y - y0) {
            act = Some(TrainAct::Open);
        }
    }
    let ts = ty::t_l().size_to(17.0);
    let ls = ty::b_m().size_to(13.0).color(t::MUTED);
    for (i, c) in rows.iter().enumerate() {
        if i > 0 {
            col.gap(ROW_GAP);
        }
        let y0 = col.y;
        let tr = trail(c, d);
        let right_w = match tr {
            Trail::Undo => 70.0,
            Trail::Days(_) | Trail::Word(_) => 110.0,
            Trail::None => 0.0,
        };
        let tw = col.w - right_w - if right_w > 0.0 { 12.0 } else { 0.0 };
        let th = cx.c.para(&row_title(c), col.x, col.y, tw, ts, 2);
        col.y += th + 2.0;
        col.y += cx.c.para(&row_line(c), col.x, col.y, tw, ls, 2);
        let h = col.y - y0;
        match tr {
            Trail::Undo => {
                let ps = ty::t_s().size_to(14.0);
                let ((_, ph), tapped) = kit::pill(cx, col.x + col.w, y0 + 2.0, "Undo", ps);
                cx.mark(format!("undo:{}", c.id), col.x + col.w - 70.0, y0, 70.0, ph + 4.0);
                if tapped {
                    act = Some(TrainAct::Undo(c.id));
                }
            }
            Trail::Days(n) => {
                let s = ty::lab_m().right();
                let w = if n == 1 { "1 day left".to_string() } else { format!("{n} days left") };
                cx.c.text(&upper(&w), col.x + col.w, y0 + (h - s.lh()) / 2.0, s);
            }
            Trail::Word(wd) => {
                let s = ty::lab_m().right().color(if wd == "Held" { t::ACCENT } else { t::CAP });
                cx.c.text(&upper(wd), col.x + col.w, y0 + (h - s.lh()) / 2.0, s);
            }
            Trail::None => {}
        }
        cx.mark(format!("change:{}", c.id), col.x, y0, tw, h);
        if act.is_none() && cx.tap(col.x, y0, tw, h) {
            act = Some(TrainAct::Open);
        }
    }
    if let Some(a) = &d.advice {
        col.gap(ROW_GAP);
        let y0 = col.y;
        let (head, line) = advice_words(a);
        let tw = col.w - 32.0;
        col.y += cx.c.para(&head, col.x, col.y, tw, ts, 2) + 2.0;
        if !line.is_empty() {
            col.y += cx.c.para(&line, col.x, col.y, tw, ls, 2);
        }
        let h = col.y - y0;
        cx.c.icon("chevron-right", col.x + col.w - 8.0, y0 + h / 2.0, 18.0, t::CAP);
        cx.mark("advice", col.x, y0, col.w, h);
        if cx.tap(col.x, y0, col.w, h) {
            act = Some(TrainAct::Gear);
        }
    }
    if let Some((left, right)) = block_words(d) {
        col.gap(22.0);
        col.pair(cx.c, &left, ty::t_m(), &right, ty::b_m().size_to(14.0).color(t::MUTED));
        col.gap(12.0);
        let y = col.take(4.0);
        kit::meter(cx.c, col.x, y, col.w, 4.0, 8.0, &block_cells(d));
    }
    act
}

/// The check-in's quiet row above the week, once a day: true when tapped.
pub fn checkin_row(cx: &mut Ctx, col: &mut Col) -> bool {
    let s = ty::b_m().size_to(14.0).color(t::MUTED);
    let h = 44.0;
    let y = col.take(h);
    cx.c.text("How did you sleep? Check in for today", col.x, y + (h - s.lh()) / 2.0, s);
    cx.c.icon("chevron-right", col.x + col.w - 8.0, y + h / 2.0, 18.0, t::CAP);
    cx.c.rect(col.x, y + h - 1.0, col.w, t::HAIR, 0.0, t::TRACK);
    cx.mark("checkin", col.x, y, col.w, h);
    cx.tap(col.x, y, col.w, h)
}

// ── The Coach page ─────────────────────────────────────────────────────

/// The page's lens.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum Lens {
    #[default]
    Week,
    Record,
    Readings,
}

/// The page's own state, from its opening until Back.
#[derive(Default, Debug)]
pub struct Local {
    pub lens: Lens,
    pub scroll: crate::ui::Scroll,
    /// The record's pages read so far, newest first (the first comes with the state).
    pub older: Vec<WeekReport>,
    /// A page was asked for from this week back and has not come.
    pub asked: Option<String>,
    /// The last page came back short: there is nothing older.
    pub done: bool,
}

impl Local {
    /// A page of the record arrived.
    pub fn take(&mut self, from: Option<String>, weeks: Vec<WeekReport>) {
        if self.asked != from {
            return;
        }
        self.asked = None;
        let known: Vec<String> = self.older.iter().map(|w| w.week_id.clone()).collect();
        let fresh: Vec<WeekReport> = weeks.into_iter().filter(|w| !known.contains(&w.week_id)).collect();
        self.done = fresh.is_empty();
        self.older.extend(fresh);
    }
}

#[derive(Default, Debug)]
pub struct Out {
    pub back: bool,
    pub cmds: Vec<Cmd>,
    /// A change's lesson link was tapped: the lesson to open.
    pub lesson: Option<String>,
}

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;

/// Draw the page; returns its content's height.
pub fn page(cx: &mut Ctx, d: &CoachData, l: &mut Local, tz: &jiff::tz::TimeZone, out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    y += open::BAR_H + 30.0;
    let over = match l.lens {
        Lens::Week => {
            let monday = date_of(d.now, tz)
                .checked_sub(jiff::Span::new().days(crate::today::weekday(date_of(d.now, tz)) as i64))
                .unwrap_or_default();
            let mut s = format!("Week of {} {}", monday.day(), MONTHS[monday.month() as usize - 1]);
            if let Some(b) = &d.block {
                s.push_str(&format!(" · block week {} of {}", b.block.week_index, b.block.planned_weeks));
            }
            s
        }
        Lens::Record => {
            let weeks = all_weeks(d, l);
            match weeks.last() {
                Some(w) => {
                    let first = date_of(w.ran_at, tz);
                    let n = weeks.len();
                    format!("Since {} {} · {n} week{}", MONTHS[first.month() as usize - 1], first.year(), if n == 1 { "" } else { "s" })
                }
                None => "No passes yet".into(),
            }
        }
        Lens::Readings => "Last 14 days · read today".into(),
    };
    let ls = ty::lab_m().size_to(12.0).color(t::CAP);
    cx.c.text_fit(&upper(&over), X, y, W, ls);
    y += ls.lh() + 10.0;
    let ts = open::ty::title();
    cx.c.text("Coach", X, y, ts);
    y += ts.lh() + 24.0;
    let words = ["This week", "Record", "Readings"];
    let on = l.lens as usize;
    let (th, hit) = open::tabs(cx, X, y, &words, on, "lens");
    if let Some(i) = hit {
        l.lens = [Lens::Week, Lens::Record, Lens::Readings][i];
        l.scroll = Default::default();
    }
    y += th + 34.0;
    let mut col = Col { x: X, w: W, y };
    match l.lens {
        Lens::Week => this_week(cx, &mut col, d, tz, out),
        Lens::Record => record(cx, &mut col, d, l, tz, out),
        Lens::Readings => readings(cx, &mut col, d),
    }
    col.y + 40.0
}

fn heading(cx: &mut Ctx, col: &mut Col, left: &str, right: &str) {
    col.pair(cx.c, &upper(left), ty::lab_l(), &upper(right), ty::lab_m());
}

/// "31.2k" for 31,200 lb.
fn short_lb(v: f64) -> String {
    if v >= 10_000.0 {
        format!("{:.1}k", v / 1000.0)
    } else {
        crate::today::thousands(v)
    }
}

/// A figure with its unit on the baseline: "4" "of 4".
fn figure_unit(c: &mut Canvas, x: f32, y: f32, fig: &str, unit: &str, fs: crate::draw::Text) -> f32 {
    let w = c.text(fig, x, y, fs);
    let us = ty::b_m().size_to(14.0).color(t::MUTED);
    if unit.is_empty() {
        return w;
    }
    let drop = c.baseline(fs) - c.baseline(us);
    w + 4.0 + c.text(unit, x + w + 4.0, y + drop, us)
}

fn this_week(cx: &mut Ctx, col: &mut Col, d: &CoachData, tz: &jiff::tz::TimeZone, out: &mut Out) {
    let Some(w) = &d.week else {
        heading(cx, col, "Last week", "");
        col.gap(14.0);
        col.para(cx.c, NOT_RUN, ty::b_m().color(t::MUTED), 3);
        fatigue(cx, col, d);
        return;
    };
    // Last week's figures, from the pass's report.
    let rv = w.report.get("review");
    let num = |k: &str| rv.and_then(|r| r.get(k)).and_then(|v| v.as_f64());
    heading(cx, col, "Last week", "");
    col.gap(14.0);
    // Placed as the drawing places them (24, 115 and 223 units in).
    let cols: Vec<Col> = [0.0, 91.0, 199.0].iter().map(|dx| Col { x: col.x + dx, w: 100.0, y: col.y }).collect();
    let fs = ty::h_l().size_to(30.0);
    let labs = ["Workouts", "Volume", "Records"];
    let lab = ty::lab_m();
    let top = col.y;
    for (i, c) in cols.iter().enumerate() {
        cx.c.text(&upper(labs[i]), c.x, top, lab);
    }
    let fy = top + lab.lh() + 6.0;
    let sessions = num("sessions_last_week").unwrap_or(0.0) as i64;
    let target = num("sessions_target").unwrap_or(0.0) as i64;
    figure_unit(cx.c, cols[0].x, fy, &sessions.to_string(), &if target > 0 { format!("of {target}") } else { String::new() }, fs);
    let vol = num("volume_last_week_lb").unwrap_or(0.0);
    figure_unit(cx.c, cols[1].x, fy, &short_lb(vol), "lb", fs);
    let prs = num("prs_last_week").unwrap_or(0.0) as i64;
    figure_unit(cx.c, cols[2].x, fy, &prs.to_string(), "", fs);
    let sy = fy + fs.lh() + 4.0;
    let prior = num("volume_prior_week_lb").unwrap_or(0.0);
    if prior > 0.0 {
        let pct = ((vol - prior) / prior * 100.0).round() as i64;
        let ss = ty::lab_m().color(if pct >= 0 { t::ACCENT } else { t::CAP });
        let word = if pct >= 0 { format!("{pct}% up") } else { format!("{}% down", -pct) };
        cx.c.text(&upper(&word), cols[1].x, sy, ss);
    }
    col.y = sy + lab.lh() + 30.0;

    // The changes.
    let rows = week_rows(d);
    let ran = date_of(w.ran_at, tz);
    let counted = rows.iter().filter(|c| c.kind != "revert").count();
    heading(cx, col, &format!("Changed {}", day_name(crate::today::weekday(ran))), &format!("{counted} of {CAP} allowed"));
    if rows.is_empty() {
        col.gap(14.0);
        col.para(cx.c, &zero_line(d), ty::b_m().color(t::MUTED), 4);
    }
    for c in rows {
        col.gap(26.0);
        change_block(cx, col, c, d, out);
    }
    fatigue(cx, col, d);
}

fn day_name(i: usize) -> &'static str {
    ["Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"][i.min(6)]
}

/// One change on This week: what, the figure, why, its evidence, Undo or its watch.
fn change_block(cx: &mut Ctx, col: &mut Col, c: &CoachChange, d: &CoachData, out: &mut Out) {
    let tr = trail(c, d);
    let right = match tr {
        Trail::Days(_) => format!("Day {} of {WATCH_DAYS}", watch_day(c, d.now)),
        Trail::Word(w) => w.to_string(),
        _ => String::new(),
    };
    let label = if c.kind == "deload" { "The whole week".to_string() } else { c.target_name.clone() };
    col.pair(cx.c, &upper(&format!("{label} · {}", kind_word(&c.kind))), ty::lab_m().size_to(12.0).color(t::MUTED), &upper(&right), ty::lab_m());
    col.gap(14.0);
    let fy = col.take(ty::h_m().lh());
    arrowed(cx.c, &figure(c), col.x, fy, ty::h_m());
    col.gap(10.0);
    col.para(cx.c, &reading(c), ty::b_m().size_to(15.0).color(t::MUTED), 4);
    let pts = series(c);
    if pts.len() >= 2 {
        col.gap(18.0);
        chart(cx.c, col, &format!("ev:{}", c.id), &pts);
    }
    let undo = tr == Trail::Undo;
    let link = lesson_of(c);
    if pts.len() >= 2 || undo || link.is_some() {
        col.gap(10.0);
        let y0 = col.y;
        let mut ly = y0 + 10.0;
        if pts.len() >= 2 {
            let cap = format!("Est. max, last {} sessions", pts.len());
            cx.c.text(&upper(&cap), col.x, y0 + 10.0, ty::lab_m());
            ly += ty::lab_m().lh() + 6.0;
        }
        // The lesson that explains it (design 48's `train--coach`: "How much work a muscle needs →").
        if let Some(l) = link {
            let ls = ty::lab_m().size_to(12.0).color(t::ACCENT);
            let w = crate::academy::link(cx.c, l.title, col.x, ly, col.w - if undo { 96.0 } else { 0.0 }, ls, false);
            cx.mark(format!("lesson:{}", c.id), col.x, ly - 12.0, w, ls.lh() + 24.0);
            if cx.tap(col.x, ly - 12.0, w, ls.lh() + 24.0) {
                out.lesson = Some(l.id.to_string());
            }
            ly += ls.lh();
        }
        if undo {
            let ((_, ph), tapped) = kit::pill(cx, col.x + col.w, y0, "Undo", ty::t_s().size_to(15.0));
            cx.mark(format!("undo:{}", c.id), col.x + col.w - 80.0, y0, 80.0, ph);
            if tapped {
                out.cmds.push(Cmd::UndoChange(c.id));
            }
            col.y = (y0 + ph).max(ly);
        } else {
            col.y = ly;
        }
    }
    if let Trail::Days(_) = tr {
        col.gap(14.0);
        let y = col.take(4.0);
        let f = watch_day(c, d.now) as f32 / WATCH_DAYS as f32;
        cx.c.rect(col.x, y, col.w, 4.0, 2.0, t::TRACK);
        cx.c.rect(col.x, y, col.w * f, 4.0, 2.0, t::ACCENT);
    }
}

/// The evidence: a line through each session's estimated max with a dot on each, numbered under.
fn chart(c: &mut Canvas, col: &mut Col, key: &str, v: &[f64]) {
    let h = 90.0;
    let (lo, hi) = v.iter().fold((f64::MAX, f64::MIN), |(a, b), x| (a.min(*x), b.max(*x)));
    let span = (hi - lo).max(hi.abs() * 0.04).max(1e-6);
    let x0 = col.x + 28.0;
    let w = col.w - 56.0;
    let y = col.take(h);
    let pts: Vec<(f32, f32)> = v
        .iter()
        .enumerate()
        .map(|(i, x)| (i as f32 / (v.len() - 1) as f32, (0.85 - ((x - lo) / span) as f32 * 0.7).clamp(0.0, 1.0)))
        .collect();
    c.stroke_path(key, &pts, x0, y, w, h, 2.0, t::ACCENT);
    let ls = ty::lab_s().center();
    for (i, p) in pts.iter().enumerate() {
        let (px, py) = (x0 + p.0 * w, y + p.1 * h);
        c.circle(px, py, 4.0, t::ACCENT);
        c.text(&(i + 1).to_string(), px, y + h + 10.0, ls);
    }
    col.y += 10.0 + ls.lh();
}

/// The fatigue score: "2 of 5", the meter to the deload line, what counts.
fn fatigue(cx: &mut Ctx, col: &mut Col, d: &CoachData) {
    col.gap(36.0);
    let f = &d.fatigue;
    heading(cx, col, "Fatigue", &format!("Deload at {}", f.threshold));
    col.gap(16.0);
    score(cx.c, col, d);
}

/// The fatigue's figure, meter and line.
fn score(c: &mut Canvas, col: &mut Col, d: &CoachData) {
    let f = &d.fatigue;
    let fs = ty::h_l().size_to(46.0);
    let top = col.y;
    let fig = f.score.map_or("None".to_string(), |s| s.to_string());
    let fw = figure_unit(c, col.x, top, &fig, &format!("of {}", f.threshold), fs);
    let mx = col.x + fw.max(110.0) + 26.0;
    let mw = col.x + col.w - mx;
    let n = f.threshold.max(1);
    let lit = f.score.unwrap_or(0);
    let cells: Vec<Rgba> = (0..n).map(|i| if i < lit { t::INK } else { t::TRACK }).collect();
    kit::meter(c, mx, top + 14.0, mw, 4.0, 8.0, &cells);
    let line = fatigue_line(d);
    let h = c.para(&line, mx, top + 30.0, mw, ty::b_m().size_to(14.0).color(t::MUTED), 3);
    col.y = (top + fs.lh()).max(top + 30.0 + h);
}

/// What the score is made of, in a sentence.
pub fn fatigue_line(d: &CoachData) -> String {
    let f = &d.fatigue;
    let fired: Vec<String> = f.checks.iter().filter(|c| c.fired).map(|c| c.name.to_lowercase()).collect();
    match (f.score, fired.as_slice()) {
        (None, _) => "Not scored yet: it needs 8 workouts over 14 days, and rests for 10 days after a deload.".into(),
        (Some(_), []) => "Nothing counts now. A build week stands.".into(),
        (Some(s), names) if s < f.threshold => format!("Counting: {}. Under the deload line.", join(names)),
        (Some(_), names) => format!("Counting: {}. At the deload line.", join(names)),
    }
}

fn join(v: &[String]) -> String {
    match v {
        [] => String::new(),
        [one] => one.clone(),
        [rest @ .., last] => format!("{} and {last}", rest.join(", ")),
    }
}

fn readings(cx: &mut Ctx, col: &mut Col, d: &CoachData) {
    let f = &d.fatigue;
    heading(cx, col, "Fatigue", &format!("Deload at {}", f.threshold));
    col.gap(16.0);
    score(cx.c, col, d);
    let fired: Vec<&relay_gym::week::fatigue::FatigueCheck> = f.checks.iter().filter(|c| c.fired).collect();
    let quiet: Vec<&relay_gym::week::fatigue::FatigueCheck> = f.checks.iter().filter(|c| !c.fired).collect();
    col.gap(36.0);
    let pts: i32 = fired.iter().map(|c| c.points).sum();
    heading(cx, col, "Counting now", &format!("{pts} point{}", if pts == 1 { "" } else { "s" }));
    if fired.is_empty() {
        col.gap(12.0);
        col.para(cx.c, "Nothing counts toward a deload now.", ty::b_m().color(t::MUTED), 2);
    }
    let ns = ty::t_l().size_to(17.0);
    let rs = ty::b_m().size_to(14.0).color(t::MUTED);
    for c in &fired {
        col.gap(16.0);
        let y0 = col.y;
        let x = col.x + 26.0;
        let w = col.w - 26.0 - 40.0;
        let mut y = y0 + cx.c.para(&c.name, x, y0, w, ns, 2);
        y += 2.0 + cx.c.para(&capital(&c.reading), x, y, w, rs, 2);
        cx.c.circle(col.x + 7.0, y0 + ns.lh() / 2.0 + 4.0, 4.5, t::ACCENT);
        let fs = ty::h_s().size_to(26.0).right();
        cx.c.text(&c.points.to_string(), col.x + col.w, y0 + (y - y0 - fs.lh()) / 2.0, fs);
        col.y = y;
    }
    col.gap(34.0);
    let shown = quiet.iter().filter(|c| !silent(c)).count();
    heading(cx, col, "Quiet", &format!("{shown} reading{}", if shown == 1 { "" } else { "s" }));
    let qs = ty::b_m().size_to(15.0).color(t::NAME_QUIET);
    let vs = ty::lab_m().right();
    for c in quiet.iter().filter(|c| !silent(c)) {
        col.gap(14.0);
        let y = col.take(qs.lh());
        let words = upper(&c.reading);
        let fitted = cx.c.fit(&words, col.w * 0.55, vs);
        let vw = cx.c.measure(&fitted, vs);
        cx.c.text_fit(&c.name, col.x, y, col.w - vw - 12.0, qs);
        cx.c.text(&fitted, col.x + col.w, y + (qs.lh() - vs.lh()) / 2.0, vs.color(t::CAP));
    }
    // The readings with nothing to read are one sentence, not a run of empty rows.
    let silent_names: Vec<String> = quiet.iter().filter(|c| silent(c)).map(|c| c.name.to_lowercase()).collect();
    let mut foot = format!("At {} points the deload comes forward, never before week 3 of a block.", f.threshold);
    if !silent_names.is_empty() {
        foot = if silent_names.len() == 1 {
            format!("{foot} {} has nothing to read yet: it comes from the watch or from rating your workouts.", capital(&join(&silent_names)))
        } else {
            format!("{foot} {} have nothing to read yet: they come from the watch and from rating your workouts.", capital(&join(&silent_names)))
        };
    }
    col.gap(40.0);
    col.para(cx.c, &foot, ty::b_m().size_to(14.0).color(t::MUTED), 5);
}

/// A change on the record in one line: "DB Curl · 12–15 to 15–20 reps", or its row title where
/// the figure already names the lift (a swap, the deload).
fn record_title(c: &CoachChange) -> String {
    match c.kind.as_str() {
        "swap" | "harder_variant" | "deload" | "revert" => row_title(c),
        _ => format!("{} · {}", c.target_name, figure(c).replace(" → ", " to ")),
    }
}

/// A reading with nothing behind it (the store says "no data").
fn silent(c: &relay_gym::week::fatigue::FatigueCheck) -> bool {
    c.reading.eq_ignore_ascii_case("no data")
}

/// A one-line serif figure with its "→" drawn (the faces have no arrow).
fn arrowed(c: &mut Canvas, s: &str, x: f32, y: f32, style: crate::draw::Text) {
    let mut cx = x;
    for (i, part) in s.split(" → ").enumerate() {
        if i > 0 {
            let aw = style.size * 0.7;
            cx += style.size * 0.2;
            c.icon("arrow-right", cx + aw / 2.0, y + style.lh() * 0.52, aw, style.color);
            cx += aw + style.size * 0.2;
        }
        cx += c.text(part, cx, y, style);
    }
}

/// Every week of the record read so far, newest first.
fn all_weeks<'a>(d: &'a CoachData, l: &'a Local) -> Vec<&'a WeekReport> {
    let mut v: Vec<&WeekReport> = d.record.iter().collect();
    for w in &l.older {
        if !v.iter().any(|x| x.week_id == w.week_id) {
            v.push(w);
        }
    }
    v
}

/// The changes the record counts: calls the coach made, gear advice and put-backs aside.
fn calls(w: &WeekReport) -> impl Iterator<Item = &CoachChange> {
    w.changes.iter().filter(|c| c.kind != "gear_advice" && c.kind != "revert")
}

/// The outcome's colour on the record's bars and legend.
fn outcome_colour(word: &str) -> Rgba {
    match word {
        "Held" => t::ACCENT,
        "On watch" => t::ACCENT.mix(t::GROUND, 0.6),
        "Put back" => t::NAME_QUIET.mix(t::GROUND, 0.2),
        _ => t::DIM,
    }
}

const WORDS: [&str; 4] = ["Held", "On watch", "Put back", "Not followed"];

fn record(cx: &mut Ctx, col: &mut Col, d: &CoachData, l: &mut Local, tz: &jiff::tz::TimeZone, out: &mut Out) {
    let weeks = all_weeks(d, l);
    let recent: Vec<&WeekReport> = weeks.iter().take(crate::today::RECORD_PAGE).copied().collect();
    let all: Vec<&CoachChange> = recent.iter().flat_map(|w| calls(w)).collect();
    let held = all.iter().filter(|c| outcome_word(c) == "Held").count();
    let watching = all.iter().filter(|c| outcome_word(c) == "On watch").count();
    let settled = all.len() - watching;
    heading(cx, col, "Calls that held", &format!("{} week{}", recent.len(), if recent.len() == 1 { "" } else { "s" }));
    col.gap(14.0);
    let fs = ty::display().size_to(64.0);
    let top = col.y;
    figure_unit(cx.c, col.x, top, &held.to_string(), &format!("of {settled}"), fs);
    col.y = top + fs.lh() + 8.0;
    let pct = if settled > 0 { format!("{}%", (held as f64 / settled as f64 * 100.0).round() as i64) } else { "None settled yet".into() };
    col.text(cx.c, &upper(&format!("{pct} · {watching} still on watch")), ty::lab_m());
    col.gap(10.0);
    // The legend.
    let ls = ty::lab_m().size_to(10.0).track(1.0);
    let ly = col.take(ls.lh());
    let mut lx = col.x;
    for w in WORDS {
        cx.c.rect(lx, ly + (ls.lh() - 8.0) / 2.0, 8.0, 8.0, 2.0, outcome_colour(w));
        lx += 13.0 + cx.c.text(&upper(w), lx + 13.0, ly, ls) + 14.0;
    }
    // A bar per week, oldest left, stacked by outcome.
    col.gap(18.0);
    let bh = 80.0;
    let by = col.take(bh);
    let n = recent.len().max(1);
    let slot = col.w / crate::today::RECORD_PAGE.max(n) as f32;
    let most = recent.iter().map(|w| calls(w).count()).max().unwrap_or(0).max(2) as f32;
    let under = open::ty::chart_label();
    let mut last_month = None;
    for (i, w) in recent.iter().rev().enumerate() {
        let x = col.x + i as f32 * slot + slot * 0.18;
        let bw = slot * 0.64;
        let mut y = by + bh;
        for word in WORDS {
            let k = calls(w).filter(|c| outcome_word(c) == word).count();
            if k == 0 {
                continue;
            }
            let h = bh * k as f32 / most;
            cx.c.rect(x, y - h, bw, h - 2.0, 4.0, outcome_colour(word));
            y -= h;
        }
        let at = date_of(w.ran_at, tz);
        let label = if i + 1 == recent.len() {
            Some("Now".to_string())
        } else if last_month != Some(at.month()) {
            Some(MONTHS[at.month() as usize - 1].to_string())
        } else {
            None
        };
        last_month = Some(at.month());
        if let Some(lb) = label {
            cx.c.text(&lb, x + bw / 2.0, by + bh + 8.0, under.center());
        }
    }
    col.y += 8.0 + under.lh();

    // On watch.
    let on_watch: Vec<&CoachChange> = all.iter().copied().filter(|c| watched(c)).collect();
    col.gap(40.0);
    heading(cx, col, "On watch", &format!("{WATCH_DAYS} days each"));
    if on_watch.is_empty() {
        col.gap(12.0);
        col.para(cx.c, "Nothing is being watched now.", ty::b_m().color(t::MUTED), 2);
    }
    let ts = ty::t_m().size_to(17.0);
    let rs = ty::b_m().size_to(15.0).color(t::MUTED);
    for c in on_watch {
        col.gap(18.0);
        let day = watch_day(c, d.now);
        let right = upper(&format!("Day {day} of {WATCH_DAYS}"));
        let rw = cx.c.measure(&right, ty::lab_m());
        let y0 = col.y;
        cx.c.text(&right, col.x + col.w, y0 + 2.0, ty::lab_m().right());
        col.y += cx.c.para(&record_title(c), col.x, y0, col.w - rw - 12.0, ts, 2) + 8.0;
        col.para(cx.c, &short_reading(c), rs, 2);
        col.gap(10.0);
        let y = col.take(3.0);
        let cells: Vec<Rgba> = (1..=WATCH_DAYS).map(|i| if i <= day { t::INK } else { t::TRACK }).collect();
        kit::meter(cx.c, col.x, y, col.w, 3.0, 6.0, &cells);
    }

    // Earlier, by week: what settled, newest first.
    col.gap(40.0);
    heading(cx, col, "Earlier · by week", "");
    let earlier: Vec<(&WeekReport, &CoachChange)> =
        weeks.iter().flat_map(|w| calls(w).filter(|c| !watched(c)).map(move |c| (*w, c))).collect();
    if earlier.is_empty() {
        col.gap(12.0);
        col.para(cx.c, "Nothing has settled yet. A change settles 14 days after it is made.", ty::b_m().color(t::MUTED), 2);
    }
    for (w, c) in earlier {
        col.gap(20.0);
        let at = date_of(c.applied_at.unwrap_or(w.ran_at), tz);
        let y0 = col.y;
        let ms = ty::lab_m();
        cx.c.text(&upper(MONTHS[at.month() as usize - 1]), col.x, y0, ms);
        cx.c.text(&at.day().to_string(), col.x, y0 + ms.lh(), ty::h_s().size_to(26.0));
        let word = outcome_word(c);
        let tw = tag(cx.c, col.x + col.w, y0 + 4.0, word);
        let x = col.x + 44.0;
        let w = col.w - 44.0 - tw - 12.0;
        let mut y = y0 + cx.c.para(&record_title(c), x, y0, w, ts, 2);
        y += 4.0 + cx.c.para(&short_reading(c), x, y, w, rs, 2);
        col.y = y.max(y0 + ms.lh() + 30.0);
    }
    // The next page of the record, asked for as soon as this one is full.
    if !l.done
        && l.asked.is_none()
        && weeks.len() >= crate::today::RECORD_PAGE
        && let Some(oldest) = weeks.last()
    {
        let from = Some(oldest.week_id.clone());
        l.asked = from.clone();
        out.cmds.push(Cmd::Record(from));
    }
}

/// An outcome's tag at the right edge `right`: Held filled, the others outlined. Returns its width.
fn tag(c: &mut Canvas, right: f32, y: f32, word: &str) -> f32 {
    let s = ty::lab_m().face(crate::draw::Weight::MonoMedium);
    let w = c.measure(&upper(word), s) + 18.0;
    let h = s.lh() + 10.0;
    let x = right - w;
    match word {
        "Held" => {
            c.rect(x, y, w, h, 4.0, t::ACCENT);
            c.text(&upper(word), x + 9.0, y + 5.0, s.color(t::ON_ACCENT));
        }
        "Put back" => {
            c.outline(x, y, w, h, 4.0, t::HAIR, t::INK);
            c.text(&upper(word), x + 9.0, y + 5.0, s.color(t::INK));
        }
        _ => {
            c.outline(x, y, w, h, 4.0, t::HAIR, t::DIM);
            c.text(&upper(word), x + 9.0, y + 5.0, s.color(t::CAP));
        }
    }
    w
}

/// "Mon".
pub fn short_day(i: usize) -> &'static str {
    SHORT[i.min(6)]
}

/// The lesson a change points to: the row's own `lesson_id` (an imported Kotlin reason's, or the
/// pass's), else the one its kind explains.
pub fn lesson_of(c: &CoachChange) -> Option<&'static relay_gym::academy::Lesson> {
    c.lesson_id.as_deref().and_then(relay_gym::academy::lesson).or_else(|| relay_gym::academy::lesson_for_change(&c.kind).and_then(relay_gym::academy::lesson))
}

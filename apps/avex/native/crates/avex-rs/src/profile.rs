//! Profile, the fourth tab (RS_SPEC 6; Relay design 48, "profile--profile", "profile--progress",
//! "-progress-volume", "-progress-effort", "profile--body", "profile--photos"): the owner's name and
//! "Training since", the Gear and Settings keys, and four lenses. Overview (all time, the four
//! counts with this week's, the month against the plan), Progress (Strength, Volume, Effort over
//! 4 weeks, 12 weeks, 6 months or all), Body (the weight's seven-day average with Log, composition
//! and size, the last weigh-ins with delete and Undo), Photos (then and now, Take photo, Import, the
//! gallery by month). Every figure comes from `relay_gym::stats` over the store's one batch
//! (`Avex::profile_rows`); a window or lens changes nothing in the store and reads nothing again.

use crate::draw::{Canvas, Rgba, Text, WIDTH};
use crate::kit::{self, Col, Ctx};
use crate::open;
use crate::theme::{self as t, ty, upper};
use crate::today::MONTHS;
use jiff::civil::Date;
use relay_gym::avex::{ProfileRows, ProfileSettings, CM_PER_IN};
use relay_gym::stats::{self, DayMark, Measure, Window};
use relay_gym::units::trim_decimal;

/// What the worker read for Profile and Settings.
#[derive(Clone, Debug, PartialEq, Default)]
pub struct ProfileData {
    pub rows: ProfileRows,
    pub settings: ProfileSettings,
    /// The store's file, on a store kept on disk.
    pub store_path: Option<String>,
    /// When `avex_export.json` was last written (ms).
    pub export_at: Option<i64>,
    /// The data folder (the photos are in its `progress_photos/`); `None` for a store in memory.
    pub data_dir: Option<std::path::PathBuf>,
    /// "From the watch": the last seven dates of Health Connect's readings against the seven before.
    pub watch: relay_gym::health::WatchWeek,
    /// How many rows of each kind Settings ▸ Your data can clear.
    pub counts: Vec<(relay_gym::avex::ClearKind, u32)>,
    /// The gear owned (the Settings index's Gear row).
    pub gear: relay_gym::gear::Gear,
    /// Days with a cardio session (rest days left out), oldest first, each with its first
    /// session: Consistency lights them as Kotlin's `buildActivityByDay` does, and a tap opens it.
    pub cardio_days: Vec<(Date, i64)>,
    /// The holidays not over yet, earliest first (Settings ▸ Training ▸ Holidays).
    pub holidays: Vec<relay_gym::avex::Holiday>,
    /// Every holiday set, past ones included: Consistency's days away and the streak's breaks.
    pub breaks: Vec<(Date, Date)>,
    /// The lifts hidden from swaps (id, name): Settings ▸ Training ▸ Hidden lifts.
    pub hidden: Vec<(String, String)>,
    /// The day it was read.
    pub today: jiff::civil::Date,
    /// The day the body parts left out for some days are back in the plan, while any is.
    pub skip_back: Option<jiff::civil::Date>,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum Lens {
    #[default]
    Overview,
    Progress,
    Body,
    Photos,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum Prog {
    #[default]
    Strength,
    Volume,
    Effort,
}

/// What Undo puts back.
#[derive(Clone, Debug, PartialEq)]
pub enum Undo {
    Weight(Date, f64),
    Photo(i64),
    /// A group of settings just reset: what they held.
    Settings(Vec<relay_gym::avex::SettingEdit>),
    /// A holiday just taken away: its first and last day.
    Holiday(Date, Date),
    /// A dumbbell pair just removed from the rack: its weight.
    Pair(f64),
    /// A lift just taken out of a day of the plan: its slot.
    Slot(String),
}

#[derive(Clone, Debug, PartialEq)]
pub enum Act {
    Gear,
    Settings,
    Session(i64),
    /// A cardio session's sheet (a cardio day on Consistency).
    Cardio(i64),
    Lift(String),
    /// The Log sheet.
    Log,
    DeleteWeight(Date, f64),
    /// Take photo (true) or Import (false): the pose sheet first.
    Photo(bool),
    OpenPhoto(i64),
    Compare,
    /// The cover band: pick a photo for it.
    Cover,
    /// The name: its sheet, here on Profile.
    Name,
}

#[derive(Default, Debug)]
pub struct Local {
    pub lens: Lens,
    pub prog: Prog,
    pub window: Window,
    /// The lift Strength leads with (`None`: the most trained in the window).
    pub lift: Option<String>,
    pub lifts_open: bool,
    /// Every photo of each month, not three.
    pub gallery_all: bool,
    /// Consistency's month stepped to with ‹ › (its first day); `None`: the default rule (this
    /// month, or last month on a month's first days).
    pub month: Option<Date>,
}

pub const X: f32 = t::PAD;
pub const W: f32 = WIDTH - 2.0 * t::PAD;
/// A lens's lead figure and the counts under it (trimmed 2026-12-05: "the things are just too
/// big"); charts run the column's width, so their ends line up with the words above and below.
const LEAD: f32 = 32.0;
const STAT: f32 = 25.0;
const CX: f32 = X;
const CW: f32 = W;

/// "412k", "31.2k", "4,830" (Kotlin `compactFigure`).
pub fn compact(v: f64) -> String {
    let v = v.max(0.0);
    if v >= 1_000_000.0 {
        format!("{:.1}M", v / 1_000_000.0)
    } else if v >= 100_000.0 {
        format!("{}k", (v / 1000.0).round() as i64)
    } else if v >= 10_000.0 {
        format!("{:.1}k", v / 1000.0)
    } else {
        crate::today::thousands(v)
    }
}

pub const FULL_MONTHS: [&str; 12] = [
    "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December",
];

/// "Training since Jun 2026", or the zero state's words.
pub fn since_line(r: &ProfileRows) -> String {
    match r.workouts.first() {
        Some(w) => format!("Training since {} {}", MONTHS[w.date.month() as usize - 1], w.date.year()),
        None => "No workouts yet".into(),
    }
}

/// A label over a serif figure with its unit and a line under it, as the drawings set the four
/// counts. Returns the bottom.
#[allow(clippy::too_many_arguments)]
pub fn stat(c: &mut Canvas, x: f32, y: f32, label: &str, figure: &str, unit: &str, under: Option<(&str, bool, Rgba)>, big: Text) -> f32 {
    let ls = ty::lab_m();
    c.text(&upper(label), x, y, ls);
    let fy = y + ls.lh() + 4.0;
    let fw = c.text(figure, x, fy, big);
    if !unit.is_empty() {
        let us = ty::b_m().size_to(15.0).color(t::MUTED);
        c.text(unit, x + fw + 5.0, fy + c.baseline(big) - c.baseline(us), us);
    }
    let mut bottom = fy + big.lh();
    if let Some((u, arrow, col)) = under {
        let us = small().color(col);
        arrow_line(c, x, bottom + 6.0, u, arrow, us);
        bottom += 6.0 + us.lh();
    }
    bottom
}

/// A mono line in capitals, led by an arrow when its words start with "+" (up) or "-" (down).
pub fn arrow_line(c: &mut Canvas, x: f32, y: f32, words: &str, arrow: bool, s: Text) {
    let (icon, rest) = match (arrow, words.strip_prefix('+'), words.strip_prefix('-')) {
        (true, Some(r), _) => (Some("arrow-up"), r),
        (true, _, Some(r)) => (Some("arrow-down"), r),
        _ => (None, words),
    };
    let mut tx = x;
    if let Some(i) = icon {
        c.icon(i, x + 5.0, y + s.lh() / 2.0, 12.0, s.color);
        tx += 18.0;
    }
    c.text(&upper(rest.trim()), tx, y, s);
}

/// A tag centred on a figure's line: `fx` is where the figure ends, `fy` its top.
pub fn tag_after(c: &mut Canvas, word: &str, fx: f32, fy: f32, figure: Text) {
    kit::tag(c, fx + 7.0, fy + (figure.lh() - kit::tag_h()) / 2.0 + 1.0, word);
}

/// The drawings' small mono lines (the change under a figure, "Training since", the legend): 10
/// units, tracked 1.2.
pub fn small() -> Text {
    ty::lab_s()
}

fn heading(c: &mut Canvas, col: &mut Col, left: &str, right: &str) {
    col.pair(c, &upper(left), ty::lab_l().color(t::INK), &upper(right), ty::lab_m());
}

/// The windows' row at the right (4W 12W 6M ALL), the chosen one in ink. Returns a pick.
fn windows(cx: &mut Ctx, y: f32, on: Window) -> Option<Window> {
    let s = ty::lab_m();
    let mut x = X + W;
    let mut hit = None;
    for w in Window::ALL.iter().rev() {
        let word = upper(w.label());
        let ww = cx.c.measure(&word, s);
        x -= ww;
        cx.c.text(&word, x, y, s.color(if *w == on { t::INK } else { t::CAP }));
        cx.mark(format!("window:{}", w.label().to_lowercase()), x - 6.0, y - 14.0, ww + 12.0, s.lh() + 28.0);
        if cx.tap(x - 6.0, y - 14.0, ww + 12.0, s.lh() + 28.0) {
            hit = Some(*w);
        }
        x -= 20.0;
    }
    hit
}

/// The cover band's height: the photo behind the name, fading into the page.
pub const COVER_H: f32 = 200.0;
/// The name's top inside the cover's fade, and with no cover, under the top keys.
const NAME_Y: f32 = 134.0;
const NAME_Y_BARE: f32 = 96.0;

/// The cover band (the old app's): the photo cut to the band, darkened under the keys and faded
/// into the page under the name. The band above the name is a tap that picks another (the keys
/// keep their own). With no cover there is no band: an image key beside the wrench picks one.
/// Returns whether a cover shows.
fn cover(cx: &mut Ctx, photos: &mut crate::photos::Loader, act: &mut Option<Act>) -> bool {
    let h = COVER_H;
    let Some(k) = photos.cover().map(str::to_string) else {
        if !photos.cover_busy() && open::bar_icon(cx, "image", "cover", 273.0, 61.0) {
            *act = Some(Act::Cover);
        }
        return false;
    };
    cx.c.image_cover(&k, 0.0, 0.0, WIDTH, h, 0.0, Rgba::WHITE);
    cx.c.rect_grad(0.0, 0.0, WIDTH, 96.0, 0.0, t::ground().a(0.55), t::ground().a(0.0));
    cx.c.rect_grad(0.0, 70.0, WIDTH, 96.0, 0.0, t::ground().a(0.0), t::ground().a(0.86));
    cx.c.rect_grad(0.0, 166.0, WIDTH, h - 166.0, 0.0, t::ground().a(0.86), t::ground());
    // Clear of the wrench and the cog (their 48-unit targets end at 290 and 85).
    let (a, b) = ([0.0, 0.0, 288.0, NAME_Y - 8.0], [288.0, 88.0, WIDTH - 288.0, NAME_Y - 96.0]);
    cx.mark("cover", a[0], a[1], a[2], a[3]);
    if cx.tap(a[0], a[1], a[2], a[3]) || cx.tap(b[0], b[1], b[2], b[3]) {
        *act = Some(Act::Cover);
    }
    true
}

/// The header every lens shares: the cover, Gear and Settings, the name (a tap changes it),
/// "Training since", the lenses.
fn header(cx: &mut Ctx, d: Option<&ProfileData>, l: &mut Local, photos: &mut crate::photos::Loader, act: &mut Option<Act>) -> Col {
    let covered = cover(cx, photos, act);
    if open::bar_icon(cx, "wrench", "gear", 314.0, 61.0) {
        *act = Some(Act::Gear);
    }
    // Settings reads what Profile reads: its key comes with the read, so a tap never lands on a
    // page still waiting for it.
    if d.is_some() && open::bar_icon(cx, "settings", "settings", 355.0, 61.0) {
        *act = Some(Act::Settings);
    }
    let mut col = Col::page(if covered { NAME_Y } else { NAME_Y_BARE });
    let name = d.map(|d| d.rows.name.trim()).filter(|n| !n.is_empty()).unwrap_or("You");
    let ns = ty::display().size_to(34.0);
    let ny = col.y;
    let nw = cx.c.measure(name, ns).min(W);
    cx.c.text_fit(name, X, ny, W, ns);
    col.take(ns.lh());
    // The name is its own key: the sheet Settings has, opened here.
    if d.is_some() {
        cx.mark("name", X - 8.0, ny - 4.0, nw + 16.0, ns.lh() + 8.0);
        if cx.tap(X - 8.0, ny - 4.0, nw + 16.0, ns.lh() + 8.0) {
            *act = Some(Act::Name);
        }
    }
    col.gap(4.0);
    let since = d.map(|d| since_line(&d.rows)).unwrap_or_default();
    col.text(cx.c, &upper(&since), small());
    col.gap(20.0);
    let (th, hit) = open::tabs(cx, X, col.y, &["Overview", "Progress", "Body", "Photos"], l.lens as usize, "lens");
    if let Some(i) = hit {
        l.lens = [Lens::Overview, Lens::Progress, Lens::Body, Lens::Photos][i];
        l.lifts_open = false;
    }
    col.take(th);
    col.gap(24.0);
    col
}

/// The tab. Returns its height and what was tapped.
pub fn page(cx: &mut Ctx, d: Option<&ProfileData>, l: &mut Local, today: Date, photos: &mut crate::photos::Loader, health: Option<&relay_gym::health::Access>) -> (f32, Option<Act>) {
    let mut act = None;
    let mut col = header(cx, d, l, photos, &mut act);
    let Some(d) = d else {
        col.para(cx.c, "Reading your history…", ty::b_m().color(t::MUTED), 1);
        return (col.y + 24.0, act);
    };
    let a = match l.lens {
        Lens::Overview => overview(cx, &mut col, d, l, today),
        Lens::Progress => progress(cx, &mut col, d, l, today),
        Lens::Body => body(cx, &mut col, d, health),
        Lens::Photos => photos_lens(cx, &mut col, d, l, photos),
    };
    (col.y + 32.0, a.or(act))
}

// ── Overview ──────────────────────────────────────────────────────────────────────────────────

fn overview(cx: &mut Ctx, col: &mut Col, d: &ProfileData, l: &mut Local, today: Date) -> Option<Act> {
    let r = &d.rows;
    let life = stats::lifetime(&r.workouts, today);
    col.text(cx.c, &upper("All time"), ty::lab_l().color(t::INK));
    col.gap(6.0);
    let big = open::ty::title().size_to(LEAD + 4.0);
    let fy = col.take(big.lh());
    let fw = cx.c.text(&compact(life.volume_lb), X, fy, big);
    let us = ty::b_l().size_to(15.0).color(t::MUTED);
    cx.c.text("lb lifted", X + fw + 8.0, fy + cx.c.baseline(big) - cx.c.baseline(us), us);
    col.gap(10.0);
    let ls = small();
    let y = col.take(ls.lh());
    if life.workouts == 0 {
        cx.c.text(&upper("Your first workout counts here"), X, y, ls);
    } else if life.volume_30d > 0.0 {
        arrow_line(cx.c, X, y, &format!("+{} in 30 days", compact(life.volume_30d)), true, ls.color(t::accent()));
    } else {
        cx.c.text(&upper("Nothing in the last 30 days"), X, y, ls);
    }
    col.gap(12.0);
    lifted_chart(cx, col, &lifted_by_month(&r.workouts, today));
    col.gap(22.0);
    // The four counts: workouts, sets, records with this week's (a PR tag with one in the last 30
    // days), the streak with its best. Each column hugs its widest line.
    // A week whose every planned day (every day, with no plan) was a holiday neither counts nor breaks.
    let away_week = |mon: Date| (0..7).filter(|i| r.plan[*i as usize] || r.plan.iter().all(|p| !p))
        .all(|i| mon.checked_add(jiff::Span::new().days(i)).is_ok_and(|day| crate::today::away(&d.breaks, day)));
    let streak = stats::streak_weeks_off(&r.workouts.iter().map(|w| w.date).collect::<Vec<_>>(), today, &away_week);
    let top = col.y;
    let fig = ty::display().size_to(STAT);
    let wk = |n: u32, words: &str| -> (String, bool, Rgba) {
        if n > 0 { (format!("+{n}{words}"), true, t::MUTED) } else { (format!("0{words}"), false, t::CAP) }
    };
    let (u0, a0, c0) = wk(life.workouts_week, " this wk");
    let (u1, a1, c1) = wk(life.sets_week, " this wk");
    let (u2, a2, c2) = wk(life.records_week, " this wk");
    let best = format!("Best {}", streak.best);
    let pr = records_in_30_days(&r.workouts, today) > 0;
    let figs = [life.workouts.to_string(), life.sets.to_string(), life.records.to_string(), streak.current.to_string()];
    let unders = [&u0, &u1, &u2, &best];
    let tag_w = if pr { 7.0 + kit::tag_size(cx.c, "PR").0 } else { 0.0 };
    let widths: Vec<f32> = ["Workouts", "Sets", "Records", "Streak"]
        .iter()
        .enumerate()
        .map(|(k, label)| {
            let f = cx.c.measure(&figs[k], fig) + if k == 3 { 5.0 + cx.c.measure("wk", ty::b_m().size_to(15.0)) } else { 0.0 } + if k == 2 { tag_w } else { 0.0 };
            let u = cx.c.measure(&upper(unders[k].trim_start_matches('+')), small()) + if unders[k].starts_with('+') { 18.0 } else { 0.0 };
            cx.c.measure(&upper(label), ty::lab_m()).max(f).max(u)
        })
        .collect();
    let gap = ((W - widths.iter().sum::<f32>()) / 3.0).clamp(12.0, 26.0);
    let mut xs = [X; 4];
    for k in 1..4 {
        xs[k] = xs[k - 1] + widths[k - 1] + gap;
    }
    let b0 = stat(cx.c, xs[0], top, "Workouts", &figs[0], "", Some((&u0, a0, c0)), fig);
    let b1 = stat(cx.c, xs[1], top, "Sets", &figs[1], "", Some((&u1, a1, c1)), fig);
    let b2 = stat(cx.c, xs[2], top, "Records", &figs[2], "", Some((&u2, a2, c2)), fig);
    if pr {
        let fw = cx.c.measure(&figs[2], fig);
        tag_after(cx.c, "PR", xs[2] + fw, top + ty::lab_m().lh() + 4.0, fig);
        cx.mark("tag:records", xs[2] + fw, top, tag_w, fig.lh());
    }
    let b3 = stat(cx.c, xs[3], top, "Streak", &figs[3], "wk", Some((&best, false, t::CAP)), fig);
    col.y = b0.max(b1).max(b2).max(b3);
    col.gap(32.0);
    // The month against the plan.
    // On a month's first days, before any planned day has come, the grid is last month's: an empty
    // grid under "no planned day has come yet" says nothing.
    // Cardio days count as trained (Kotlin's activityByDay): each one with no workout goes in as a
    // workout of its own whose id is the session's, negated, so a tap knows which page to open.
    let ws = with_cardio(&r.workouts, &d.cardio_days);
    let off = |day: Date| crate::today::away(&d.breaks, day);
    let mut of = today;
    let mut m = stats::consistency_off(today, r.plan, &ws, today, r.plan_since, &off);
    if m.planned == 0
        && r.plan.iter().any(|p| *p)
        && let Ok(last) = today.first_of_month().yesterday()
    {
        let before = stats::consistency_off(last, r.plan, &ws, today, r.plan_since, &off);
        // Only a month that was trained in: someone a day into the app has no last month to read.
        if before.hit > 0 {
            m = before;
            of = last;
        }
    }
    // A month stepped to with ‹ › wins over the rule, kept within what can be shown.
    let (first, newest) = (first_month(&ws), today.first_of_month());
    if let Some(mo) = l.month.map(|mo| mo.max(first.unwrap_or(newest)).min(newest)) {
        of = mo;
        m = stats::consistency_off(mo, r.plan, &ws, today, r.plan_since, &off);
    }
    let shown = of.first_of_month();
    let can_back = first.is_some_and(|f| shown > f);
    let can_next = shown < newest;
    let name = if of.year() == today.year() {
        FULL_MONTHS[of.month() as usize - 1].to_string()
    } else {
        format!("{} {}", MONTHS[of.month() as usize - 1], of.year())
    };
    match month_steps(cx, col, &name, can_back, can_next) {
        Some(-1) => l.month = shown.yesterday().ok().map(|d| d.first_of_month()),
        Some(_) => l.month = shown.checked_add(jiff::ToSpan::months(1)).ok(),
        None => {}
    }
    col.gap(14.0);
    let line = match (m.planned, m.on_plan_pct()) {
        (0, _) if r.plan.iter().all(|p| !p) => "No weekdays planned · set them in Settings".to_string(),
        (0, _) => "No planned day has come yet this month".to_string(),
        (p, Some(pct)) => format!("{} of {p} planned days · {pct}% on plan", m.hit),
        (p, None) => format!("{} of {p} planned days", m.hit),
    };
    col.text(cx.c, &upper(&line), small());
    col.gap(14.0);
    let (cw, ch, gx, gy) = ((W - 6.0 * 4.5) / 7.0, 22.0, 4.5, 4.0);
    let mut act = None;
    let rows = m.cells.len().div_ceil(7);
    let gy0 = col.take(rows as f32 * (ch + gy) - gy);
    for (i, cell) in m.cells.iter().enumerate() {
        let (cxi, row) = (i % 7, i / 7);
        let x = X + cxi as f32 * (cw + gx);
        let y = gy0 + row as f32 * (ch + gy);
        let fill = match cell {
            DayMark::Outside => t::ground().mix(t::tile(), 0.6),
            DayMark::Trained(_) => t::accent(),
            DayMark::Deload(_) => t::accent().mix(t::ground(), 0.42),
            DayMark::Missed => t::tile2().mix(t::INK, 0.06),
            DayMark::Rest | DayMark::Holiday => t::tile(),
            DayMark::Ahead => t::tile().mix(t::ground(), 0.5),
        };
        cx.c.rect(x, y, cw, ch, 4.0, fill);
        if *cell == DayMark::Holiday {
            // Away: the sun, the rest moon's holiday sibling.
            cx.c.icon("sun", x + cw / 2.0, y + ch / 2.0, 14.0, t::CAP);
        }
        if let DayMark::Trained(id) | DayMark::Deload(id) = cell {
            let day = i + 1 - (m.cells.len() - days_in(of));
            cx.mark(format!("day:{day}"), x, y - 2.0, cw, ch + 4.0);
            if cx.tap(x, y - 2.0, cw, ch + 4.0) {
                act = Some(if *id < 0 { Act::Cardio(-*id) } else { Act::Session(*id) });
            }
        }
    }
    col.gap(20.0);
    let ly = col.take(small().lh());
    let mut lx = X;
    for (word, c) in [("Trained", t::accent()), ("Deload", t::accent().mix(t::ground(), 0.42)), ("Missed", t::tile2().mix(t::INK, 0.06)), ("Rest", t::tile())] {
        let s = small();
        cx.c.rect(lx, ly + (s.lh() - 8.0) / 2.0, 8.0, 8.0, 2.0, c);
        let ww = cx.c.text(&upper(word), lx + 14.0, ly, s);
        lx += 14.0 + ww + 24.0;
    }
    // Days away get their key only in a month that holds some.
    if m.cells.contains(&DayMark::Holiday) {
        let s = small();
        let y = col.take(s.lh() + 8.0) + 8.0;
        cx.c.icon("sun", X + 4.0, y + s.lh() / 2.0, 12.0, t::CAP);
        cx.c.text(&upper("Holiday · off the count"), X + 14.0, y, s);
    }
    act
}

/// The workouts with each cardio day that has none as a workout of its own, its id the session's
/// negated (Consistency's grid lights both; `stats::consistency` reads workouts only).
/// The days already taken are a set: a scan of every workout per cardio day was workouts × days.
pub fn with_cardio(ws: &[stats::Workout], cardio: &[(Date, i64)]) -> Vec<stats::Workout> {
    let mut out = ws.to_vec();
    let mut taken: std::collections::HashSet<Date> = ws.iter().map(|w| w.date).collect();
    for (date, id) in cardio {
        if taken.insert(*date) {
            out.push(stats::Workout { id: -*id, date: *date, volume_lb: 0.0, sets: 0, records: 0, deload: false });
        }
    }
    out
}

/// The month of the first thing logged (a workout or a cardio session), its first day.
pub fn first_month(ws: &[stats::Workout]) -> Option<Date> {
    ws.iter().map(|w| w.date).min().map(|d| d.first_of_month())
}

/// Consistency's heading with the month between ‹ and › at the right (Kotlin `MonthStep`: a step
/// that cannot be taken is drawn in the track and does nothing). Returns -1 or 1 for a step taken.
fn month_steps(cx: &mut Ctx, col: &mut Col, month: &str, back: bool, next: bool) -> Option<i32> {
    let (ls, ms) = (ty::lab_l().color(t::INK), ty::lab_m().color(t::INK));
    let h = ls.lh().max(ms.lh());
    let top = col.take(h);
    cx.c.text(&upper("Consistency"), X, top + (h - ls.lh()) / 2.0, ls);
    let mid = top + h / 2.0;
    let (icon, pad) = (14.0, 10.0);
    let rx = X + W - icon / 2.0;
    let word = upper(month);
    let mw = cx.c.measure(&word, ms);
    let lx = rx - icon / 2.0 - pad - mw - pad - icon / 2.0;
    cx.c.icon("chevron-right", rx, mid, icon, if next { t::INK } else { t::track() });
    cx.c.text(&word, rx - icon / 2.0 - pad, top + (h - ms.lh()) / 2.0, ms.right());
    cx.c.icon("chevron-left", lx, mid, icon, if back { t::INK } else { t::track() });
    let mut step = None;
    for (name, x, ok, dir) in [("month-back", lx, back, -1), ("month-next", rx, next, 1)] {
        // The touch reaches past the glyph, as Kotlin's touchSlop does.
        let r = [x - icon / 2.0 - pad, mid - 24.0, icon + 2.0 * pad, 48.0];
        cx.mark(name, r[0], r[1], r[2], r[3]);
        if cx.tap(r[0], r[1], r[2], r[3]) && ok {
            step = Some(dir);
        }
    }
    step
}

/// Records set in the 30 days up to today, today included: the PR tag beside Records.
pub fn records_in_30_days(ws: &[stats::Workout], today: Date) -> u32 {
    let from = today.checked_sub(jiff::Span::new().days(29)).unwrap_or(today);
    ws.iter().filter(|w| w.date >= from && w.date <= today).map(|w| w.records).sum()
}

/// All time lifted by the end of each month (this month: to today), from the first workout's month
/// to today's, the last 12 at most (each still counting everything before it). One month alone is
/// led by the month before at zero, so the line rises from somewhere; no workouts gives the last
/// six months at zero.
pub fn lifted_by_month(ws: &[stats::Workout], today: Date) -> Vec<(i8, f64)> {
    let month_of = |d: Date| d.year() as i32 * 12 + d.month() as i32 - 1;
    let now = month_of(today);
    let done: Vec<&stats::Workout> = ws.iter().filter(|w| w.date <= today).collect();
    let first = done.iter().map(|w| month_of(w.date)).min();
    let start = match first {
        Some(f) if f == now => now - 1,
        Some(f) => f.max(now - 11),
        None => now - 5,
    };
    (start..=now)
        .map(|m| (((m % 12) + 1) as i8, done.iter().filter(|w| month_of(w.date) <= m).map(|w| w.volume_lb).sum()))
        .collect()
}

/// The red area of all time lifted by month, the months under it (Relay design 52, "pf").
fn lifted_chart(cx: &mut Ctx, col: &mut Col, months: &[(i8, f64)]) {
    let ch = 50.0;
    let y = col.take(ch);
    let n = months.len().max(1);
    // From the column's left edge to its right one, as the figure over it and the counts under it.
    let step = W / (n.max(2) - 1) as f32;
    let max = months.iter().map(|m| m.1).fold(0.0, f64::max);
    let pts: Vec<(f32, f32)> = months
        .iter()
        .enumerate()
        .map(|(i, (_, v))| (step * i as f32, if max > 0.0 { ch * (1.0 - (v / max) as f32 * 0.92) } else { ch - 1.0 }))
        .collect();
    if max > 0.0 {
        let sm = open::smooth(&pts, 0.0, ch);
        let sig = format!("{}:{}", n, (max / 100.0).round() as i64);
        cx.c.fill_paths(&format!("lifted-area:{sig}"), &[&open::area_path(&sm, ch)], 0.0, 1.0, X, y, None, t::accent().a(0.2));
        let norm: Vec<(f32, f32)> = sm.iter().map(|(a, b)| (a / W, b / ch)).collect();
        cx.c.stroke_path(&format!("lifted-line:{sig}"), &norm, X, y, W, ch, 2.0, t::accent());
    } else {
        // Honest at zero: the baseline the line will rise from.
        let (a, b) = (pts.first().map_or(0.0, |p| p.0), pts.last().map_or(W, |p| p.0));
        cx.c.rect(X + a, y + ch - 1.0, b - a, 2.0, 1.0, t::track());
    }
    col.gap(7.0);
    let ls = open::ty::chart_label().color(t::CAP);
    let ly = col.take(ls.lh());
    let every = if n > 7 { 2 } else { 1 };
    for (i, (m, _)) in months.iter().enumerate() {
        if (n - 1 - i).is_multiple_of(every) {
            // The first month starts at the edge and the last ends at it; the rest sit under their point.
            let s = if i == 0 { ls } else if i + 1 == n { ls.right() } else { ls.center() };
            cx.c.text(MONTHS[*m as usize - 1], X + pts[i].0, ly, s);
        }
    }
}

fn days_in(d: Date) -> usize {
    d.days_in_month() as usize
}

// ── Progress ──────────────────────────────────────────────────────────────────────────────────

/// One lift over the window, worded for its row.
#[derive(Clone, Debug, PartialEq)]
pub struct LiftRow {
    pub id: String,
    pub name: String,
    pub figure: String,
    /// "+6 lb", "+3 reps", "-2 lb"; `None` under two weeks.
    pub change: Option<String>,
    pub trend: stats::LiftTrend,
    pub bouts: usize,
    /// The last workout of it beat every one before it, in the window's last four weeks: a PR.
    pub record: bool,
}

/// Whether the last of `bouts` beat every one before it (two at least), on or after `since`.
pub fn is_record(bouts: &[stats::Bout], m: Measure, since: Date) -> bool {
    let Some((last, before)) = bouts.split_last() else { return false };
    let Some(v) = stats::bout_figure(last, m) else { return false };
    let best = before.iter().filter_map(|b| stats::bout_figure(b, m)).reduce(f64::max);
    last.date >= since && best.is_some_and(|b| v > b + 1e-9)
}

/// The data bars and cells that are not the one lit: the accent, quieter.
pub fn red_quiet() -> Rgba {
    t::accent().mix(t::ground(), 0.45)
}

fn is_dumbbell(id: &str, unit: &str) -> bool {
    relay_gym::library::by_id(id).map_or(unit == "db", |d| d.unit == relay_gym::library::ExerciseUnit::Dumbbell)
}

fn is_bodyweight(id: &str, unit: &str) -> bool {
    relay_gym::library::by_id(id).map_or(unit == "bw", |d| d.unit == relay_gym::library::ExerciseUnit::Bodyweight)
}

/// The figure a measure reads as ("105 lb", "20 lb × 15", "15 reps").
pub fn measure_figure(m: Measure, v: f64) -> String {
    match m {
        Measure::EstMax => format!("{} lb", v.round() as i64),
        Measure::RepsAt(p) => format!("{} lb × {}", trim_decimal(p), v.round() as i64),
        Measure::Reps => format!("{} reps", v.round() as i64),
    }
}

pub fn measure_change(m: Measure, d: f64) -> String {
    let n = d.round() as i64;
    if n == 0 {
        return "0".into();
    }
    let sign = if n < 0 { "-" } else { "+" };
    match m {
        Measure::EstMax => format!("{sign}{} lb", n.abs()),
        _ => format!("{sign}{} rep{}", n.abs(), if n.abs() == 1 { "" } else { "s" }),
    }
}

/// Every lift trained in the window, most recently trained first.
pub fn lift_rows(r: &ProfileRows, weeks: &[Date]) -> Vec<LiftRow> {
    let mut out: Vec<(Date, LiftRow)> = Vec::new();
    let since = weeks.len().checked_sub(4).and_then(|k| weeks.get(k)).or(weeks.first()).copied().unwrap_or_default();
    for (id, name, unit, bouts) in r.bouts() {
        let m = stats::measure_of(is_bodyweight(&id, &unit), is_dumbbell(&id, &unit), &bouts, r.heaviest_pair);
        let trend = stats::lift_trend(&bouts, m, weeks);
        let Some(now) = trend.now else { continue };
        let last = bouts.last().map(|b| b.date).unwrap_or_default();
        let n = trend.weekly.iter().flatten().count();
        out.push((last, LiftRow {
            figure: measure_figure(m, now),
            change: trend.change.map(|c| measure_change(m, c)),
            name: relay_gym::library::by_id(&id).map_or(name, |d| d.name.to_string()),
            id,
            record: is_record(&bouts, m, since),
            trend,
            bouts: n,
        }));
    }
    out.sort_by(|a, b| b.0.cmp(&a.0).then(b.1.bouts.cmp(&a.1.bouts)));
    out.into_iter().map(|x| x.1).collect()
}

/// A line through `vals` (gaps skipped), its points in 0..1 with the top at 0.
fn line_points(vals: &[Option<f64>], pad: f64) -> Vec<(f32, f32)> {
    let got: Vec<f64> = vals.iter().flatten().copied().collect();
    let (lo, hi) = got.iter().fold((f64::MAX, f64::MIN), |(a, b), v| (a.min(*v), b.max(*v)));
    let rng = (hi - lo).max(pad);
    let mid = (hi + lo) / 2.0;
    let n = (vals.len().max(2) - 1) as f32;
    vals.iter()
        .enumerate()
        .filter_map(|(i, v)| v.map(|v| (i as f32 / n, (0.5 + (mid - v) / rng * 0.9) as f32)))
        .collect()
}

/// Week numbers under a 4- or 12-week chart; the first and last dates under a longer one.
fn week_ticks(c: &mut Canvas, y: f32, x0: f32, w: f32, weeks: &[Date]) {
    let n = weeks.len();
    if n <= 12 {
        for k in 0..n {
            let x = x0 + w * k as f32 / (n.max(2) - 1) as f32;
            let s = ty::mono_s().color(t::CAP);
            c.text(&(k + 1).to_string(), x, y, if k == 0 { s } else if k + 1 == n { s.right() } else { s.center() });
        }
    } else if let (Some(a), Some(b)) = (weeks.first(), weeks.last()) {
        let f = |d: &Date| upper(&format!("{} {}", d.day(), MONTHS[d.month() as usize - 1]));
        c.text(&f(a), x0, y, ty::lab_s());
        c.text(&f(b), x0 + w, y, ty::lab_s().right());
    }
}

fn progress(cx: &mut Ctx, col: &mut Col, d: &ProfileData, l: &mut Local, today: Date) -> Option<Act> {
    // The three lens keys: outlined, the chosen one lifted with an ink edge (the selected chip of
    // the log sheet and Settings' sheets); the page's red stays with its data.
    let ks = ty::t_s().size_to(14.0);
    let mut kx = X;
    let ky = col.y;
    let kh = 37.0;
    for (i, word) in ["Strength", "Volume", "Effort"].iter().enumerate() {
        let kw = cx.c.measure(word, ks) + 28.0;
        let on = l.prog as usize == i;
        if on {
            cx.c.rect(kx, ky, kw, kh, t::KEY_R, t::tile2());
            cx.c.outline(kx, ky, kw, kh, t::KEY_R, 1.5, t::INK);
        } else {
            cx.c.outline(kx, ky, kw, kh, t::KEY_R, t::HAIR, t::outline().mix(t::CAP, 0.35));
        }
        cx.c.text(word, kx + kw / 2.0, ky + (kh - ks.lh()) / 2.0, ks.center().color(if on { t::INK } else { t::MUTED }));
        cx.mark(format!("prog:{}", word.to_lowercase()), kx, ky - 4.0, kw, kh + 8.0);
        if cx.tap(kx, ky - 4.0, kw, kh + 8.0) {
            l.prog = [Prog::Strength, Prog::Volume, Prog::Effort][i];
            l.lifts_open = false;
        }
        kx += kw + 6.0;
    }
    col.take(kh);
    col.gap(24.0);
    let first = d.rows.workouts.first().map(|w| w.date);
    let weeks = l.window.weeks(today, first);
    let hs = ty::lab_l().color(t::INK);
    let hy = col.y;
    if let Some(w) = windows(cx, hy + (hs.lh() - ty::lab_m().lh()) / 2.0, l.window) {
        l.window = w;
    }
    match l.prog {
        Prog::Strength => strength(cx, col, d, l, &weeks),
        Prog::Volume => volume(cx, col, d, l.window, &weeks, today),
        Prog::Effort => effort(cx, col, d, l.window, &weeks),
    }
}

fn change_line(cx: &mut Ctx, col: &mut Col, words: &str, good: bool) {
    let s = small().color(if good { t::accent() } else { t::MUTED });
    let y = col.take(s.lh());
    arrow_line(cx.c, X, y, words, true, s);
}

fn lead(cx: &mut Ctx, col: &mut Col, figure: &str, unit: &str) {
    lead_at(cx, col, figure, unit, LEAD);
}

fn lead_at(cx: &mut Ctx, col: &mut Col, figure: &str, unit: &str, size: f32) {
    lead_full(cx, col, figure, unit, size, None);
}

/// A lead figure with a red tag after its unit (PR, BEST) when it is a record.
fn lead_tagged(cx: &mut Ctx, col: &mut Col, figure: &str, unit: &str, tag_word: Option<&str>) {
    lead_full(cx, col, figure, unit, LEAD, tag_word);
}

fn lead_full(cx: &mut Ctx, col: &mut Col, figure: &str, unit: &str, size: f32, tag_word: Option<&str>) {
    let big = open::ty::title().size_to(size);
    let fy = col.take(big.lh());
    let fw = cx.c.text(figure, X, fy, big);
    let us = ty::b_l().size_to(15.0).color(t::MUTED);
    let uw = cx.c.text(unit, X + fw + 8.0, fy + cx.c.baseline(big) - cx.c.baseline(us), us);
    if let Some(word) = tag_word {
        // On the unit's line, as the drawings set a tag beside a figure.
        let h = kit::tag_h();
        let base = fy + cx.c.baseline(big);
        kit::tag(cx.c, X + fw + 8.0 + uw + 8.0, base - h + 1.0, word);
        cx.mark(format!("tag:lead:{}", word.to_lowercase()), X + fw + 8.0 + uw + 8.0, fy, 30.0, big.lh());
    }
}

/// A faint red area under a line through `pts` (0..1 across and down the box `x, y, w, h`).
pub fn red_area(cx: &mut Ctx, key: &str, pts: &[(f32, f32)], x: f32, y: f32, w: f32, h: f32) {
    if pts.len() < 2 {
        return;
    }
    let units: Vec<(f32, f32)> = pts.iter().map(|(a, b)| (a * w, b * h)).collect();
    cx.c.fill_paths(&format!("{key}:area"), &[&open::area_path(&units, h)], 0.0, 1.0, x, y, None, t::accent().a(0.14));
}

fn strength(cx: &mut Ctx, col: &mut Col, d: &ProfileData, l: &mut Local, weeks: &[Date]) -> Option<Act> {
    let rows = lift_rows(&d.rows, weeks);
    let hs = ty::lab_l().color(t::INK);
    let Some(i) = l.lift.as_ref().and_then(|k| rows.iter().position(|r| &r.id == k))
        .or_else(|| rows.iter().enumerate().max_by_key(|(i, r)| (r.bouts, std::cmp::Reverse(*i))).map(|x| x.0))
    else {
        col.text(cx.c, &upper("Every lift"), hs);
        col.gap(16.0);
        col.text(cx.c, "None yet", ty::display().size_to(LEAD).color(t::DIM));
        col.gap(8.0);
        col.para(cx.c, &format!("Nothing lifted {}. Each lift's estimated max shows here week by week once you train it.", l.window.words()), ty::b_m().size_to(15.0).color(t::MUTED), 3);
        return None;
    };
    let lead_row = rows[i].clone();
    let y = col.y;
    let name = upper(&lead_row.name);
    let nw = cx.c.text_fit(&name, X, y, W - 170.0, hs).min(W - 170.0);
    cx.c.icon(if l.lifts_open { "chevron-up" } else { "chevron-down" }, X + nw + 14.0, y + hs.lh() / 2.0, 16.0, t::INK);
    cx.mark("lift-pick", X - 8.0, y - 14.0, nw + 40.0, hs.lh() + 28.0);
    if cx.tap(X - 8.0, y - 14.0, nw + 40.0, hs.lh() + 28.0) {
        l.lifts_open = !l.lifts_open;
    }
    col.take(hs.lh());
    if let Some(rv) = crate::kit::reveal(cx, "profile-lifts", l.lifts_open, col.y) {
        col.gap(10.0);
        for r in &rows {
            let yy = col.y;
            let s = ty::t_m().color(if r.id == lead_row.id { t::accent() } else { t::MUTED });
            cx.c.text(&r.name, X + 4.0, yy + 8.0, s);
            cx.mark(format!("pick:{}", r.id), X, yy, W, s.lh() + 16.0);
            if cx.tap(X, yy, W, s.lh() + 16.0) {
                l.lift = Some(r.id.clone());
                l.lifts_open = false;
            }
            col.take(s.lh() + 16.0);
        }
        col.y = crate::kit::reveal_end(cx, rv, col.y);
    }
    col.gap(14.0);
    let tr = &lead_row.trend;
    let now = tr.now.unwrap_or(0.0);
    let unit = match tr.measure {
        Measure::EstMax => "lb est. max".to_string(),
        Measure::RepsAt(p) => format!("reps at {} lb", trim_decimal(p)),
        Measure::Reps => "reps, best set".to_string(),
    };
    lead_tagged(cx, col, &format!("{}", now.round() as i64), &unit, lead_row.record.then_some("PR"));
    col.gap(10.0);
    match tr.change {
        Some(c) if c.abs() >= 0.5 => change_line(cx, col, &format!("{} {}", measure_change(tr.measure, c), l.window.words()), c > 0.0),
        Some(_) => change_line(cx, col, &format!("Level {}", l.window.words()), false),
        None => change_line(cx, col, "One week trained in the window", false),
    }
    col.gap(18.0);
    let ch = 60.0;
    let cy = col.take(ch);
    let pts = line_points(&tr.weekly, if tr.measure == Measure::EstMax { 10.0 } else { 3.0 });
    let key = format!("str:{}:{}:{}", lead_row.id, l.window.label(), tr.weekly.iter().flatten().map(|v| (*v * 10.0) as i64).sum::<i64>());
    red_area(cx, &key, &pts, CX, cy, CW, ch);
    cx.c.stroke_path(&key, &pts, CX, cy, CW, ch, 2.0, t::accent());
    col.gap(18.0);
    let ty0 = col.take(ty::mono_s().lh());
    week_ticks(cx.c, ty0, CX, CW, weeks);
    col.gap(30.0);
    heading(cx.c, col, "Every lift", match l.window { Window::W4 => "4 weeks", Window::W12 => "12 weeks", Window::M6 => "6 months", Window::All => "All time" });
    col.gap(12.0);
    let mut act = None;
    let ns = ty::t_m().size_to(15.5);
    let fs = ty::h_s().size_to(17.5).right();
    let cs = small().right();
    for r in &rows {
        let y = col.y;
        let rh = 37.0;
        kit::row_wash(cx, X, y, W, rh);
        let fw = cx.c.measure(&r.figure, fs);
        let mut name_w = 190.0f32;
        if r.record {
            let (tw, th) = kit::tag_size(cx.c, "PR");
            let tx = X + 266.0 - fw - 8.0 - tw;
            kit::tag(cx.c, tx, y + (rh - th) / 2.0, "PR");
            cx.mark(format!("tag:lift:{}", r.id), tx, y, tw, rh);
            name_w = name_w.min(tx - X - 10.0);
        }
        cx.c.text_fit(&r.name, X, y + (rh - ns.lh()) / 2.0, name_w, ns);
        cx.c.text(&r.figure, X + 266.0, y + (rh - fs.lh()) / 2.0, fs);
        if r.change.is_none() || r.change.as_deref().is_some_and(|c| c.starts_with("0")) {
            cx.c.text(&upper(if r.change.is_none() { "New" } else { "Level" }), X + W, y + (rh - cs.lh()) / 2.0, cs.color(t::CAP));
        } else if let Some(c) = &r.change {
            let up = c.starts_with('+');
            let s = cs.color(if up { t::accent() } else { t::CAP });
            let words = upper(c.trim_start_matches(['+', '-']));
            let ww = cx.c.text(&words, X + W, y + (rh - s.lh()) / 2.0, s);
            cx.c.icon(if c.starts_with('-') { "arrow-down" } else { "arrow-up" }, X + W - ww - 10.0, y + rh / 2.0, 12.0, s.color);
        }
        cx.mark(format!("lift:{}", r.id), X, y, W, rh);
        if cx.tap(X, y, W, rh) {
            act = Some(Act::Lift(r.id.clone()));
        }
        col.take(rh);
    }
    act
}

fn volume(cx: &mut Ctx, col: &mut Col, d: &ProfileData, window: Window, weeks: &[Date], today: Date) -> Option<Act> {
    col.text(cx.c, &upper("Lifted each week"), ty::lab_l().color(t::INK));
    col.gap(14.0);
    let v = stats::weekly_volume(&d.rows.workouts, weeks);
    // The last full week leads; the week under way is drawn but not read as a verdict.
    let n = v.len();
    let last = if n >= 2 { &v[n - 2] } else { &v[n - 1] };
    if v.iter().all(|w| w.volume_lb <= 0.0) {
        col.text(cx.c, "None yet", ty::display().size_to(LEAD).color(t::DIM));
        col.gap(8.0);
        col.para(cx.c, &format!("Nothing lifted {}. Each week's pounds stack up here as bars.", window.words()), ty::b_m().size_to(15.0).color(t::MUTED), 3);
    } else {
        // BEST when the last full week is the heaviest of the window (and not the only one).
        let heaviest = v.iter().take(n.saturating_sub(1).max(1)).map(|w| w.volume_lb).fold(0.0, f64::max);
        let best = v.iter().filter(|w| w.volume_lb > 0.0).count() >= 2 && last.volume_lb > 0.0 && last.volume_lb >= heaviest;
        lead_tagged(cx, col, &compact(last.volume_lb), "lb last week", best.then_some("Best"));
        col.gap(10.0);
        let before = if n >= 3 { Some(&v[n - 3]) } else { None };
        match before {
            Some(b) if b.volume_lb > 0.0 => {
                let pct = ((last.volume_lb - b.volume_lb) / b.volume_lb * 100.0).round() as i64;
                if pct == 0 {
                    change_line(cx, col, "Level with the week before", false);
                } else {
                    change_line(cx, col, &format!("{}{}% on the week before", if pct > 0 { "+" } else { "-" }, pct.abs()), pct > 0);
                }
            }
            _ => change_line(cx, col, "Nothing the week before", false),
        }
        col.gap(24.0);
        let bh = 64.0;
        let by = col.take(bh);
        let max = v.iter().map(|w| w.volume_lb).fold(1.0, f64::max) as f32;
        let cw = W / n as f32;
        for (k, w) in v.iter().enumerate() {
            let h = (bh * w.volume_lb as f32 / max).max(if w.volume_lb > 0.0 { 3.0 } else { 1.0 });
            let lead_bar = k + 2 == n || (n == 1 && k == 0);
            let col_ = if w.volume_lb <= 0.0 { t::track() } else if lead_bar { t::accent() } else if w.deload { t::BAR } else { red_quiet() };
            cx.c.rect(X + cw * k as f32 + cw * 0.18, by + bh - h, cw * 0.64, h, 2.0, col_);
        }
        col.gap(10.0);
        let my = col.take(ty::mono_s().lh());
        let mut seen = None;
        for (k, w) in v.iter().enumerate() {
            let end = w.monday.checked_add(jiff::Span::new().days(6)).unwrap_or(w.monday);
            let m = if w.monday.day() == 1 || end.month() != w.monday.month() { Some(end.month()) } else if k == 0 { Some(w.monday.month()) } else { None };
            if let Some(m) = m.filter(|m| Some(*m) != seen) {
                seen = Some(m);
                if n <= 26 || k % 4 == 0 {
                    cx.c.text(MONTHS[m as usize - 1], X + cw * k as f32 + cw * 0.18, my, ty::b_s().size_to(11.0).color(t::CAP));
                }
            }
        }
        let deloads = v.iter().filter(|w| w.deload).count();
        if deloads > 0 {
            col.gap(14.0);
            let words = match deloads {
                1 => "The short week is a deload".to_string(),
                2 => "The two short weeks are deloads".to_string(),
                n => format!("The {n} short weeks are deloads"),
            };
            col.text(cx.c, &upper(&words), ty::lab_m());
        }
    }
    // Sets per muscle this week against the range the volume model keeps it in.
    col.gap(30.0);
    heading(cx.c, col, "Sets per muscle", "This week");
    col.gap(12.0);
    let bands = bands_in_plan(stats::muscle_bands(&d.rows.muscle_sets(stats::monday(today))), &d.settings.skips);
    let scale = 24.0;
    // The track stops short of the count at the right.
    let (tx, tw) = (X + 132.0, 148.0);
    let ns = ty::t_m().size_to(17.0);
    for b in &bands {
        let y = col.y;
        let rh = 29.0;
        cx.c.text(b.name, X, y + (rh - ns.lh()) / 2.0, ns);
        let my = y + rh / 2.0;
        cx.c.rect(tx, my - 1.0, tw, 2.0, 1.0, t::track());
        let at = |n: f32| tx + tw * (n / scale).min(1.0);
        cx.c.rect(at(b.low as f32), my - 4.0, at(b.high as f32) - at(b.low as f32), 8.0, 4.0, t::outline());
        let dx = at(b.sets as f32);
        if b.under() > 0 {
            cx.c.circle(dx, my, 6.0, t::accent());
            cx.c.circle(dx, my, 4.0, t::ground());
        } else {
            cx.c.circle(dx, my, 6.0, t::accent());
        }
        cx.c.text(&upper(&format!("{} set{}", b.sets, if b.sets == 1 { "" } else { "s" })), X + W, y + (rh - ty::lab_m().lh()) / 2.0, ty::lab_m().color(t::INK).right());
        col.take(rh);
    }
    col.gap(14.0);
    col.para(cx.c, &bands_sentence(&bands), ty::b_m().size_to(15.0).color(t::MUTED), 3);
    None
}

/// The groups the plan trains: one left out for good has no range to be under (the hinge kept
/// for the lower back is not leg work to count).
pub fn bands_in_plan(mut bands: Vec<stats::MuscleBand>, skips: &relay_gym::avex::Skips) -> Vec<stats::MuscleBand> {
    use relay_gym::avex::SkipFor::Always;
    bands.retain(|b| !((b.name == "Legs" && skips.legs == Always) || (b.name == "Arms" && skips.arms == Always)));
    bands
}

/// The sentence under the sets per muscle: the first group out of its range, by how much.
pub fn bands_sentence(b: &[stats::MuscleBand]) -> String {
    let n = |k: u32| match k {
        1 => "one set".to_string(),
        2 => "two sets".to_string(),
        k => format!("{k} sets"),
    };
    if b.iter().all(|m| m.sets == 0) {
        return "No working sets yet this week. Each group's range is the band; the dot is where the week stands.".into();
    }
    if let Some(m) = b.iter().find(|m| m.under() > 0) {
        return format!("{} is {} under its range of {} to {}.", m.name, n(m.under()), m.low, m.high);
    }
    if let Some(m) = b.iter().find(|m| m.over() > 0) {
        return format!("{} is {} over its range of {} to {}.", m.name, n(m.over()), m.low, m.high);
    }
    "Every group is inside its range this week.".into()
}

fn effort(cx: &mut Ctx, col: &mut Col, d: &ProfileData, window: Window, weeks: &[Date]) -> Option<Act> {
    col.text(cx.c, &upper("Average effort"), ty::lab_l().color(t::INK));
    col.gap(14.0);
    let start = weeks.first().copied().unwrap_or_default();
    let sets: Vec<&relay_gym::avex::SetRow> = d.rows.sets.iter().filter(|s| s.date >= start).collect();
    let all = stats::effort(sets.iter().map(|s| &s.set));
    let weekly: Vec<Option<f64>> = weeks
        .iter()
        .map(|m| {
            let end = m.checked_add(jiff::Span::new().days(7)).unwrap_or(*m);
            stats::effort(sets.iter().filter(|s| s.date >= *m && s.date < end).map(|s| &s.set)).avg_rpe
        })
        .collect();
    match all.avg_rpe {
        Some(a) => {
            lead(cx, col, &format!("{a:.1}"), &format!("RPE · {} rep{} left", (10.0 - a).round() as i64, if (10.0 - a).round() as i64 == 1 { "" } else { "s" }));
            col.gap(10.0);
            let steady = stats::steady_weeks(&weekly);
            let s = ty::lab_m();
            col.text(cx.c, &upper(&if steady >= 2 { format!("Steady for {steady} weeks") } else { "Moved from the week before".into() }), s);
            col.gap(26.0);
            let ch = 60.0;
            let cy = col.take(ch);
            let pts = line_points(&weekly, 1.0);
            let key = format!("eff:{}:{}", window.label(), weekly.iter().flatten().map(|v| (*v * 10.0) as i64).sum::<i64>());
            red_area(cx, &key, &pts, CX, cy, CW, ch);
            cx.c.stroke_path(&key, &pts, CX, cy, CW, ch, 2.0, t::accent());
            for (px, py) in &pts {
                cx.c.circle(CX + CW * px, cy + ch * py, 3.5, t::accent());
            }
            col.gap(14.0);
            let ty0 = col.take(ty::mono_s().lh());
            week_ticks(cx.c, ty0, CX, CW, weeks);
        }
        None => {
            col.text(cx.c, "None logged", ty::display().size_to(LEAD).color(t::DIM));
            col.gap(8.0);
            col.para(cx.c, &format!("No set {} carries an effort. Answer \u{201c}How many more could you have done?\u{201d} after a lift and it reads here.", window.words()), ty::b_m().size_to(15.0).color(t::MUTED), 3);
        }
    }
    col.gap(34.0);
    heading(cx.c, col, "Reps left, by set", match window { Window::W4 => "4 weeks", Window::W12 => "12 weeks", Window::M6 => "6 months", Window::All => "All time" });
    col.gap(12.0);
    let shares = all.shares();
    let top = shares.iter().copied().max().unwrap_or(0);
    for (k, label) in ["0", "1", "2", "3", "4+"].iter().enumerate() {
        let y = col.y;
        let rh = 30.0;
        let fs = ty::h_s().size_to(20.0);
        cx.c.text(label, X, y + (rh - fs.lh()) / 2.0, fs);
        let bw = (W - 110.0) * shares[k] as f32 / 100.0;
        let lead_bar = shares[k] == top && top > 0;
        if all.rated() > 0 {
            cx.c.rect(X + 34.0, y + rh / 2.0 - 5.0, bw.max(2.0), 10.0, 2.0, if lead_bar { t::accent() } else { red_quiet() });
        } else {
            cx.c.rect(X + 34.0, y + rh / 2.0 - 1.0, W - 110.0, 2.0, 1.0, t::track());
        }
        cx.c.text(&format!("{}%", shares[k]), X + W, y + (rh - ty::mono_s().lh()) / 2.0, ty::mono_s().color(t::INK).right());
        col.take(rh);
    }
    col.gap(26.0);
    heading(cx.c, col, "Not logged", &format!("{} of {} sets", all.unrated, all.total));
    col.gap(10.0);
    let words = if all.total == 0 {
        "No working sets in the window.".to_string()
    } else if all.unrated == 0 {
        "Every set carries its effort.".to_string()
    } else {
        "A set with no effort tells the coach nothing about how close to failure you went, so it leans on your reps alone.".to_string()
    };
    col.para(cx.c, &words, ty::b_m().size_to(15.0).color(t::MUTED), 3);
    None
}

// ── Body ──────────────────────────────────────────────────────────────────────────────────────

fn body(cx: &mut Ctx, col: &mut Col, d: &ProfileData, health: Option<&relay_gym::health::Access>) -> Option<Act> {
    let mut act = None;
    let hs = ty::lab_l().color(t::INK);
    heading(cx.c, col, "Weight · 7-day average", "90 days");
    col.gap(14.0);
    let r = stats::weight_reading(&d.rows.weights);
    // Log: the small outlined key at the right of the figure.
    let (lw, lh) = (100.0, 31.0);
    let ly = col.y + 6.0;
    let ks = ty::t_m().size_to(17.0).center();
    cx.c.outline(X + W - lw, ly, lw, lh, t::KEY_R, t::HAIR, t::CAP);
    if cx.pressed(X + W - lw, ly, lw, lh) {
        cx.c.rect(X + W - lw, ly, lw, lh, t::KEY_R, t::WASH);
    }
    cx.c.text("Log", X + W - lw / 2.0, ly + (lh - ks.lh()) / 2.0, ks);
    cx.mark("log", X + W - lw, ly - 6.0, lw, lh + 12.0);
    if cx.tap(X + W - lw, ly - 6.0, lw, lh + 12.0) {
        act = Some(Act::Log);
    }
    match &r {
        Some(r) => {
            lead_at(cx, col, &format!("{:.1}", r.avg_lb), "lb", LEAD + 4.0);
            col.gap(10.0);
            let words = crate::today::weight_change_words(r);
            let s = small().color(t::MUTED);
            let y = col.take(s.lh());
            match r.change {
                Some((dd, _)) if dd.abs() >= 0.05 => {
                    let w = words.replace(" down", "").replace(" up", "");
                    arrow_line(cx.c, X, y, &format!("{}{w}", if dd < 0.0 { "-" } else { "+" }), true, s);
                }
                _ => {
                    cx.c.text(&upper(&words), X, y, s);
                }
            }
            col.gap(18.0);
            let ch = 64.0;
            let cy = col.take(ch);
            let vals: Vec<Option<f64>> = r.series.iter().map(|x| Some(x.1)).collect();
            let start = r.latest.checked_sub(jiff::Span::new().days(90)).unwrap_or(r.latest);
            let pts: Vec<(f32, f32)> = {
                let lp = line_points(&vals, 2.0);
                r.series.iter().zip(lp).map(|((d, _), (_, y))| (((*d - start).get_days() as f32 / 90.0).clamp(0.0, 1.0), y)).collect()
            };
            if let [(px, _)] = pts[..] {
                // One weigh-in is a point, not a line: a dot on its day, and when the line comes.
                cx.c.circle(CX + CW * px, cy + ch / 2.0, 4.0, t::accent());
                cx.mark("bw:dot", CX + CW * px - 4.0, cy + ch / 2.0 - 4.0, 8.0, 8.0);
                let ns = ty::mono_s().color(t::CAP);
                let nx = if px > 0.5 { CX } else { CX + CW };
                let tt = if px > 0.5 { ns } else { ns.right() };
                cx.c.text(&upper("The line starts at the second weigh-in"), nx, cy + ch / 2.0 - ns.lh() - 10.0, tt);
            } else {
                let sm = open::smooth(&pts, 0.0, 1.0);
                let key = format!("bw:{}:{}", r.series.len(), (r.avg_lb * 10.0) as i64);
                red_area(cx, &key, &sm, CX, cy, CW, ch);
                cx.c.stroke_path(&key, &sm, CX, cy, CW, ch, 2.0, t::accent());
            }
            col.gap(18.0);
            // The months the 90 days run through, each under its first day.
            let ty0 = col.take(ty::mono_s().lh());
            let mut day = start;
            while day <= r.latest {
                if day.day() == 1 {
                    let at = (day - start).get_days() as f32 / 90.0;
                    // Under its day, kept inside the column at the right edge.
                    let (word, ms) = (crate::today::MONTHS[day.month() as usize - 1], ty::mono_s().color(t::CAP));
                    let mx = (CX + CW * at).min(CX + CW - cx.c.measure(word, ms));
                    cx.c.text(word, mx, ty0, ms);
                }
                let Ok(next) = day.tomorrow() else { break };
                day = next;
            }
        }
        None => {
            lead(cx, col, "None yet", "");
            col.gap(10.0);
            col.para(cx.c, "Log a weigh-in and its 7-day average shows here, with the line over 90 days.", ty::b_m().size_to(15.0).color(t::MUTED), 3);
        }
    }
    // Composition and size.
    col.gap(32.0);
    heading(cx.c, col, "Composition and size", "30 days");
    col.gap(16.0);
    let top = col.y;
    let fig = ty::display().size_to(STAT);
    let of = |k: &str| -> Vec<(Date, f64)> { d.rows.metrics.iter().filter(|m| m.kind == k).map(|m| (m.date, m.value)).collect() };
    let cols = [("body_fat", "Body fat", "%", 1.0, "pts"), ("waist", "Waist", "in", 1.0 / CM_PER_IN, "in"), ("lean_mass", "Muscle", "lb", 1.0, "lb")];
    let mut bottom = top;
    for (k, (kind, label, unit, f, du)) in cols.iter().enumerate() {
        let x = X + [0.0, 92.0, 185.0][k];
        let b = match stats::metric_reading(&of(kind)) {
            Some(m) => {
                let under = match m.change {
                    Some(c) if (c * f).abs() >= 0.05 => format!("{}{:.1} {du}", if c < 0.0 { "-" } else { "+" }, (c * f).abs()),
                    Some(_) => "Level".into(),
                    None => "One reading".into(),
                };
                stat(cx.c, x, top, label, &format!("{:.1}", m.latest * f), unit, Some((&under, true, t::MUTED)), fig)
            }
            // Nothing logged: "None", a size down so three of them do not run together.
            None => stat(cx.c, x, top, label, "None", "", Some(("Not logged", false, t::CAP)), fig.size_to(24.0).color(t::DIM)),
        };
        bottom = bottom.max(b);
    }
    col.y = bottom;
    if let Some(a) = from_the_watch(cx, col, d, health) {
        act = Some(a);
    }
    // The last weigh-ins, each with its delete.
    col.gap(32.0);
    let shown: Vec<&(Date, f64)> = d.rows.weights.iter().rev().take(4).collect();
    col.pair(cx.c, &upper("Weigh-ins"), hs, &upper(&format!("{} logged", d.rows.weights.len())), ty::lab_m());
    col.gap(8.0);
    if shown.is_empty() {
        col.gap(4.0);
        col.para(cx.c, "None logged. Log adds today's.", ty::b_m().size_to(15.0).color(t::MUTED), 2);
    }
    for (date, lb) in shown {
        let y = col.y;
        let rh = 40.0;
        let ds = ty::lab_m();
        cx.c.text(&upper(&format!("{} {} {}", crate::today::SHORT[crate::today::weekday(*date)], date.day(), MONTHS[date.month() as usize - 1])), X, y + (rh - ds.lh()) / 2.0, ds);
        let fs = ty::h_s().size_to(20.0);
        cx.c.text(&format!("{lb:.1} lb"), X + 120.0, y + (rh - fs.lh()) / 2.0, fs);
        cx.c.icon("close", X + W - 10.0, y + rh / 2.0, 16.0, t::CAP);
        cx.mark(format!("delete-weight:{date}"), X + W - 44.0, y, 48.0, rh);
        if cx.tap(X + W - 44.0, y, 48.0, rh) {
            act = Some(Act::DeleteWeight(*date, *lb));
        }
        col.take(rh);
    }
    act
}

/// The one line "From the watch" says when it has nothing to show (stage 9): what to do, the
/// Settings row being the way.
pub fn watch_empty_words(health: Option<&relay_gym::health::Access>) -> &'static str {
    match health {
        None => "Sleep, resting heart rate and HRV come from Health Connect on the phone.",
        Some(a) if !a.available => "Health Connect needs Android 14 or later on this phone.",
        Some(a) if a.granted.is_empty() => "Let Avex RS read Health Connect: Settings, Health Connect.",
        Some(_) => "Nothing from the watch yet. It arrives once Samsung Health has synced a night.",
    }
}

/// One column of "From the watch": its x, label, figure and unit, and the line under it.
type WatchCol<'a> = (f32, &'a str, Option<(String, String)>, (String, bool));

/// "From the watch" (Relay design 48, profile--body): sleep, resting heart rate and HRV over the
/// last seven nights against the seven before; one line instead when there is nothing.
fn from_the_watch(cx: &mut Ctx, col: &mut Col, d: &ProfileData, health: Option<&relay_gym::health::Access>) -> Option<Act> {
    let w = &d.watch;
    col.gap(32.0);
    let right = if w.nights > 0 { format!("{} night{}", w.nights, if w.nights == 1 { "" } else { "s" }) } else { String::new() };
    heading(cx.c, col, "From the watch", &right);
    col.gap(16.0);
    if w.sleep.is_none() && w.resting_hr.is_none() && w.hrv.is_none() {
        let s = ty::b_m().size_to(15.0).color(t::MUTED);
        let y0 = col.y;
        col.para(cx.c, watch_empty_words(health), s, 3);
        let tappable = health.is_some_and(|a| a.available);
        if tappable {
            cx.mark("watch-settings", X, y0 - 6.0, W, col.y - y0 + 12.0);
            if cx.tap(X, y0 - 6.0, W, col.y - y0 + 12.0) {
                return Some(Act::Settings);
            }
        }
        return None;
    }
    let top = col.y;
    let fig = ty::display().size_to(STAT);
    let arrowed = |c: Option<f64>, words: &dyn Fn(f64) -> String| -> (String, bool) {
        match c {
            Some(c) if words(c.abs()) != words(0.0) => (format!("{}{}", if c < 0.0 { "-" } else { "+" }, words(c.abs())), true),
            Some(_) => ("Level".into(), false),
            None => ("First week".into(), false),
        }
    };
    let mut bottom = top;
    let cols: [WatchCol; 3] = [
        (0.0, "Sleep", w.sleep.map(|(m, _)| (format!("{:.1}", m / 60.0), "h".into())), arrowed(w.sleep.and_then(|s| s.1), &|v| format!("{:.1} h", v / 60.0))),
        (75.0, "Resting HR", w.resting_hr.map(|(b, _)| (format!("{}", b.round() as i64), "bpm".into())), arrowed(w.resting_hr.and_then(|s| s.1), &|v| format!("{}", v.round() as i64))),
        (183.0, "HRV", w.hrv.map(|(v, _)| (format!("{}", v.round() as i64), "ms".into())), arrowed(w.hrv.and_then(|s| s.1), &|v| format!("{}%", v.round() as i64))),
    ];
    for (dx, label, value, (under, arrow)) in cols {
        let b = match value {
            Some((v, unit)) => stat(cx.c, X + dx, top, label, &v, &unit, Some((&under, arrow, t::MUTED)), fig),
            None => stat(cx.c, X + dx, top, label, "0", "", Some(("No reading", false, t::CAP)), fig.color(t::DIM)),
        };
        bottom = bottom.max(b);
    }
    col.y = bottom;
    None
}

// ── Photos ────────────────────────────────────────────────────────────────────────────────────

/// "JUN 14, 2026".
pub fn photo_date(d: Date) -> String {
    upper(&format!("{} {}, {}", MONTHS[d.month() as usize - 1], d.day(), d.year()))
}

/// A photo tile: the picture (or a dark tile while it loads), its words over a shade at the foot.
#[allow(clippy::too_many_arguments)]
pub fn tile(cx: &mut Ctx, photos: &mut crate::photos::Loader, p: &stats::Photo, x: f32, y: f32, w: f32, h: f32, lines: &[String]) {
    cx.c.rect(x, y, w, h, 6.0, t::tile2());
    if photos.want(cx.c, &p.file_name) {
        cx.c.image_cover(&crate::photos::key(&p.file_name), x, y, w, h, 6.0, Rgba::WHITE);
    } else {
        cx.c.icon("person", x + w / 2.0, y + h / 2.0 - 10.0, w.min(h) * 0.3, t::DIM);
    }
    let s = small().color(t::INK);
    let lh = s.lh();
    let n = lines.len() as f32;
    cx.c.rect_grad(x, y + h - n * lh - 34.0, w, n * lh + 34.0, 6.0, Rgba::hex(0x000000).a(0.0), Rgba::hex(0x000000).a(0.55));
    for (i, l) in lines.iter().enumerate() {
        cx.c.text(l, x + 12.0, y + h - 14.0 - (n - i as f32) * lh, s);
    }
}

fn weight_words(lb: Option<f64>) -> String {
    lb.map(|w| upper(&format!("{:.1} lb", w))).unwrap_or_default()
}

fn photos_lens(cx: &mut Ctx, col: &mut Col, d: &ProfileData, l: &mut Local, photos: &mut crate::photos::Loader) -> Option<Act> {
    let mut act = None;
    let ps = &d.rows.photos;
    let hs = ty::lab_l().color(t::INK);
    let tn = stats::then_and_now(ps);
    let y = col.y;
    cx.c.text(&upper("Then and now"), X, y, hs);
    if tn.is_some() {
        let s = ty::lab_m().color(t::accent());
        let lw = cx.c.measure(&upper("Compare"), s) + 6.0 + s.size * 1.25;
        let cw = crate::academy::link(cx.c, "Compare", X + W - lw, y, W, s, false);
        cx.mark("compare", X + W - cw - 10.0, y - 14.0, cw + 20.0, s.lh() + 28.0);
        if cx.tap(X + W - cw - 10.0, y - 14.0, cw + 20.0, s.lh() + 28.0) {
            act = Some(Act::Compare);
        }
    }
    col.take(hs.lh());
    col.gap(16.0);
    let (tw, th) = ((W - 8.0) / 2.0, 180.0);
    let ty0 = col.take(th);
    match &tn {
        Some(tn) => {
            for (k, p) in [&tn.then, &tn.now].iter().enumerate() {
                let x = X + k as f32 * (tw + 8.0);
                tile(cx, photos, p, x, ty0, tw, th, &[photo_date(p.date), weight_words(p.weight_lb)]);
                cx.mark(format!("photo:{}", p.id), x, ty0, tw, th);
                if cx.tap(x, ty0, tw, th) {
                    act = Some(Act::OpenPhoto(p.id));
                }
            }
            col.gap(14.0);
            let s = ty::lab_m();
            let y = col.take(s.lh());
            let pose = tn.pose.map(|p| format!("{} · ", p)).unwrap_or_default();
            cx.c.text(&upper(&format!("{pose}{}", tn.apart)), X, y, s);
            if let Some(dw) = tn.weight_change_lb.filter(|d| d.abs() >= 0.05) {
                let words = upper(&format!("{:.1} lb", dw.abs()));
                let ww = cx.c.text(&words, X + W, y, s.color(t::INK).right());
                cx.c.icon(if dw < 0.0 { "arrow-down" } else { "arrow-up" }, X + W - ww - 10.0, y + s.lh() / 2.0, 12.0, t::INK);
            }
        }
        None => {
            for k in 0..2 {
                let x = X + k as f32 * (tw + 8.0);
                cx.c.rect(x, ty0, tw, th, 6.0, t::tile());
                cx.c.icon("person", x + tw / 2.0, ty0 + th / 2.0 - 10.0, 48.0, t::DIM);
                cx.c.text(&upper(if k == 0 { "Then" } else { "Now" }), x + 12.0, ty0 + th - 14.0 - ty::lab_m().lh(), ty::lab_m());
            }
            col.gap(14.0);
            let words = if ps.len() == 1 { "One photo so far. A second one of the same pose sits beside it here." } else { "Two photos of the same pose, months apart, sit side by side here." };
            col.para(cx.c, words, ty::b_m().size_to(15.0).color(t::MUTED), 3);
        }
    }
    col.gap(20.0);
    // Take photo (the page's one filled key) and Import.
    let kw = (W - 8.0) / 2.0;
    let ky = col.y;
    let (kh, took) = kit::light(cx, X, ky, kw, "Take photo");
    let tt = ty::t_m().semi().center();
    let tw_ = cx.c.measure("Take photo", tt);
    cx.c.icon("camera", X + kw / 2.0 + tw_ / 2.0 + 18.0, ky + kh / 2.0, 20.0, t::on_accent());
    cx.mark("take-photo", X, ky, kw, kh);
    if took {
        act = Some(Act::Photo(true));
    }
    let (_, picked) = kit::outlined(cx, X + kw + 8.0, ky, kw, "Import");
    let iw = cx.c.measure("Import", tt);
    cx.c.icon("image", X + kw + 8.0 + kw / 2.0 + iw / 2.0 + 18.0, ky + kh / 2.0, 20.0, t::INK);
    cx.mark("import-photo", X + kw + 8.0, ky, kw, kh);
    if picked {
        act = Some(Act::Photo(false));
    }
    col.take(kh);
    col.gap(28.0);
    // The gallery by month.
    let y = col.y;
    cx.c.text(&upper(&format!("Gallery · {} photo{}", ps.len(), if ps.len() == 1 { "" } else { "s" })), X, y, hs);
    let months = stats::gallery_by_month(ps, l.gallery_all);
    if months.iter().any(|m| m.count > 3) {
        let s = ty::lab_m().color(t::accent());
        let words = if l.gallery_all { "Fewer" } else { "All" };
        let lw = cx.c.measure(&upper(words), s) + 6.0 + s.size * 1.25;
        let ww = crate::academy::link(cx.c, words, X + W - lw, y, W, s, false);
        cx.mark("gallery-all", X + W - ww - 10.0, y - 14.0, ww + 20.0, s.lh() + 28.0);
        if cx.tap(X + W - ww - 10.0, y - 14.0, ww + 20.0, s.lh() + 28.0) {
            l.gallery_all = !l.gallery_all;
        }
    }
    col.take(hs.lh());
    if months.is_empty() {
        col.gap(14.0);
        col.para(cx.c, "No photos yet. They stay on this phone: nothing here sends them anywhere.", ty::b_m().size_to(15.0).color(t::MUTED), 3);
    }
    let (gw, gh) = ((W - 2.0 * 6.0) / 3.0, 118.0);
    for m in &months {
        col.gap(18.0);
        col.text(cx.c, &upper(FULL_MONTHS[m.month as usize - 1]), ty::lab_m());
        col.gap(12.0);
        let rows = m.tiles.len().div_ceil(3);
        let gy = col.take(rows as f32 * (gh + 6.0) - 6.0);
        for (i, p) in m.tiles.iter().enumerate() {
            let x = X + (i % 3) as f32 * (gw + 6.0);
            let y = gy + (i / 3) as f32 * (gh + 6.0);
            let pose = if p.pose.is_empty() { upper(&format!("{} {}", MONTHS[p.date.month() as usize - 1], p.date.day())) } else { p.pose.clone() };
            tile(cx, photos, p, x, y, gw, gh, &[pose, weight_words(p.weight_lb)]);
            cx.mark(format!("photo:{}", p.id), x, y, gw, gh);
            if cx.tap(x, y, gw, gh) {
                act = Some(Act::OpenPhoto(p.id));
            }
        }
    }
    act
}

// ── The Log sheet and the pose sheet ─────────────────────────────────────────────────────────

pub const LOG_WEIGHT: &str = "log-weight";
pub const LOG_FAT: &str = "log-fat";
pub const LOG_WAIST: &str = "log-waist";

#[derive(Debug, Default, Clone, PartialEq)]
pub struct LogSheet {
    pub weight: String,
    pub fat: String,
    pub waist: String,
    pub error: Option<String>,
}

#[derive(Debug, Clone, PartialEq)]
pub enum LogAct {
    /// Weight (lb), body fat (%), waist (cm): each `None` when left empty.
    Save(Option<f64>, Option<f64>, Option<f64>),
    Close,
}

/// What the Log sheet read: weight (lb), body fat (%), waist (cm), each `None` when left empty.
pub type Logged = (Option<f64>, Option<f64>, Option<f64>);

/// Reads the sheet's three fields: numbers in their ranges, at least one filled; or the words.
pub fn read_log(s: &LogSheet) -> Result<Logged, String> {
    let num = |t: &str, what: &str, lo: f64, hi: f64| -> Result<Option<f64>, String> {
        let t = t.trim();
        if t.is_empty() {
            return Ok(None);
        }
        match t.parse::<f64>() {
            Ok(v) if v >= lo && v <= hi => Ok(Some(v)),
            _ => Err(format!("{what} is a number from {} to {}.", trim_decimal(lo), trim_decimal(hi))),
        }
    };
    let w = num(&s.weight, "Weight", 50.0, 700.0)?;
    let f = num(&s.fat, "Body fat", 2.0, 70.0)?;
    let waist = num(&s.waist, "Waist", 15.0, 80.0)?.map(|i| i * CM_PER_IN);
    if w.is_none() && f.is_none() && waist.is_none() {
        return Err("Type a weight, a body fat or a waist first.".into());
    }
    Ok((w, f, waist))
}

/// The Log sheet: today's weight, body fat and waist, one commit. A field takes the keyboard.
pub fn log_sheet(cx: &mut Ctx, s: &mut LogSheet, bottom: f32) -> Option<LogAct> {
    let x = 16.0;
    let w = WIDTH - 32.0;
    let hs = ty::lab_l().color(t::MUTED);
    let fh = 58.0;
    let h = 22.0 + hs.lh() + 18.0 + 3.0 * (fh + 10.0) + if s.error.is_some() { 44.0 } else { 0.0 } + 70.0 + 20.0;
    let top = crate::workout::sheet_frame(cx, h, bottom, 1.0);
    let mut y = top + 22.0;
    cx.c.text(&upper("Log today"), x + 8.0, y, hs);
    y += hs.lh() + 18.0;
    let fs = ty::h_s().size_to(24.0);
    for (id, label, unit) in [(LOG_WEIGHT, "Weight", "lb"), (LOG_FAT, "Body fat", "%"), (LOG_WAIST, "Waist", "in")] {
        let on = cx.focus.is(id);
        cx.c.rect(x, y, w, fh, t::TILE_R, t::tile());
        if on {
            cx.c.outline(x, y, w, fh, t::TILE_R, t::HAIR, t::accent());
        }
        cx.c.text(&upper(label), x + 16.0, y + (fh - ty::lab_m().lh()) / 2.0, ty::lab_m());
        let text = if on { cx.focus.text.clone() } else { match id { LOG_WEIGHT => s.weight.clone(), LOG_FAT => s.fat.clone(), _ => s.waist.clone() } };
        let shown = text.clone();
        let us = ty::b_m().size_to(15.0).color(t::MUTED);
        let uw = cx.c.measure(unit, us);
        let tw = cx.c.measure(&shown, fs);
        let tx = x + w - 16.0 - uw - 8.0 - tw;
        cx.c.text(&shown, tx, y + (fh - fs.lh()) / 2.0, fs.color(if text.is_empty() { t::DIM } else { t::INK }));
        if on {
            kit::caret(cx, "", tx + tw, y + (fh - fs.lh()) / 2.0, fs.lh(), fs);
        }
        cx.c.text(unit, x + w - 16.0, y + (fh - us.lh()) / 2.0 + 3.0, us.right());
        cx.mark(id, x, y, w, fh);
        let value = match id { LOG_WEIGHT => s.weight.clone(), LOG_FAT => s.fat.clone(), _ => s.waist.clone() };
        kit::field(cx, id, [x, y, w, fh], &value, kit::Kb::Number);
        if cx.focus.is(id) {
            let t = cx.focus.text.clone();
            match id {
                LOG_WEIGHT => s.weight = t,
                LOG_FAT => s.fat = t,
                _ => s.waist = t,
            }
        }
        if cx.focus.entered(id) {
            cx.focus.blur();
        }
        y += fh + 10.0;
    }
    if let Some(e) = &s.error {
        y += 6.0;
        y += cx.c.para(e, x + 8.0, y, w - 16.0, ty::b_m().color(t::accent()), 2) + 18.0;
    }
    y += 10.0;
    let (_, save) = kit::light(cx, x, y, w, "Save");
    cx.mark("log-save", x, y, w, 50.0);
    if save {
        cx.focus.blur();
        match read_log(s) {
            Ok((a, b, c)) => return Some(LogAct::Save(a, b, c)),
            Err(e) => s.error = Some(e),
        }
        return None;
    }
    if crate::workout::sheet_out(cx, top) {
        return Some(LogAct::Close);
    }
    None
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PoseAct {
    Pick(Option<&'static str>),
    Close,
}

/// The pose sheet before Take photo or Import: Front, Side, Back, or no pose.
pub fn pose_sheet(cx: &mut Ctx, take: bool, bottom: f32) -> Option<PoseAct> {
    let x = 16.0;
    let w = WIDTH - 32.0;
    let hs = ty::lab_l().color(t::MUTED);
    let rh = 52.0;
    let cap = if take { "The camera opens next. The photo stays on this phone." } else { "The photo picker opens next. The copy stays on this phone." };
    let cs = ty::b_s().size_to(13.0).color(t::MUTED);
    let h = 22.0 + hs.lh() + 10.0 + cs.lh() + 16.0 + 4.0 * (rh + 2.0) + 24.0;
    let top = crate::workout::sheet_frame(cx, h, bottom, 1.0);
    let mut y = top + 22.0;
    cx.c.text(&upper("Which pose?"), x + 8.0, y, hs);
    y += hs.lh() + 10.0;
    cx.c.text(cap, x + 8.0, y, cs);
    y += cs.lh() + 16.0;
    let mut out = None;
    let opts: [(&str, Option<&'static str>); 4] = [("Front", Some("FRONT")), ("Side", Some("SIDE")), ("Back", Some("BACK")), ("No pose", None)];
    for (i, (word, pose)) in opts.iter().enumerate() {
        crate::workout::member(cx, x, y, w, rh, i == 0, i == 3);
        let s = ty::t_m().semi();
        cx.c.text(word, x + 18.0, y + (rh - s.lh()) / 2.0, s);
        cx.mark(format!("pose:{}", word.to_lowercase()), x, y, w, rh);
        if cx.tap(x, y, w, rh) {
            out = Some(PoseAct::Pick(*pose));
        }
        y += rh + 2.0;
    }
    if out.is_none() && crate::workout::sheet_out(cx, top) {
        return Some(PoseAct::Close);
    }
    out
}

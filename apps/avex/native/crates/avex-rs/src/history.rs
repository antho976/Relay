//! History (RS_SPEC 3.2), ported from the Kotlin `SessionHistoryScreen` (2026-10-21 "Open panel"
//! design) and mixed with the RS look in Relay design 52 (page 3, frame "History · mixed"): the back
//! and search glyphs, the title and its count line, the lens row (All, Gym, Cardio, PRs), this
//! month as a strip of cells, one a day with a dot under today's (red: lifted, half red: cardio only,
//! lighter: a lifting day today or to come, an empty frame: one missed, dark: nothing planned) with
//! "3 of 16 planned", then every workout and cardio entry,
//! newest first, under This week, Last week and then each month. A row is the weekday over the
//! day, the name with its PR tag, "52 min · Squat 275×5", and each lift against its own last time
//! as small bars (a pulse glyph on a cardio row). A tap opens the workout's page.
//!
//! The store pages ([`PAGE`] rows a page): the first page brings the month headers and the count
//! line for the whole query, and the next page is asked for while the list is scrolled, the rows
//! already in staying on screen. Every read goes through the worker.

use jiff::civil::Date;
use jiff::tz::TimeZone;
use relay_gym::avex::{CardioRow, HistoryCounts, HistoryKind, HistoryRow, MonthCount, TopSet, WorkoutRow};
use relay_gym::library::ExerciseUnit;

use crate::kit::{self, Ctx};
use crate::open::{self, ty};
use crate::store::{Cmd, HistoryAsk, HistoryPage};
use crate::theme as t;
use crate::today;
use crate::ui::Scroll;

/// Rows a page.
pub const PAGE: usize = 30;
/// The next page is asked for when this little of the list is left under the screen.
pub const AHEAD: f32 = 900.0;
/// The lenses, in the row's order.
pub const LENSES: [(HistoryKind, &str); 4] = [
    (HistoryKind::All, "All"),
    (HistoryKind::Gym, "Gym"),
    (HistoryKind::Cardio, "Cardio"),
    (HistoryKind::Records, "PRs"),
];
/// The search field's id.
pub const SEARCH: &str = "history-search";

/// History's own state, kept while a workout's page is open over it.
#[derive(Debug)]
pub struct Local {
    pub kind: HistoryKind,
    pub query: String,
    pub search_open: bool,
    pub rows: Vec<HistoryRow>,
    pub months: Vec<MonthCount>,
    pub counts: HistoryCounts,
    /// This month's days, the 1st first (the strip under the lenses).
    pub heat: Vec<Day>,
    /// The first answer is in (nothing is said before it, so "no sessions" never flashes).
    pub loaded: bool,
    /// The store has nothing past the rows held.
    pub done: bool,
    /// A page is on its way.
    pub loading: bool,
    /// The query's number: an answer to an older one is dropped.
    pub n: u64,
    pub plate_lb: f64,
    pub scroll: Scroll,
}

impl Default for Local {
    fn default() -> Self {
        Local {
            kind: HistoryKind::All,
            query: String::new(),
            search_open: false,
            rows: Vec::new(),
            months: Vec::new(),
            counts: HistoryCounts::default(),
            heat: Vec::new(),
            loaded: false,
            done: false,
            loading: false,
            n: 0,
            plate_lb: relay_gym::units::PLATE_LB,
            scroll: Scroll::default(),
        }
    }
}

impl Local {
    /// A new query (the lens or the search changed): its first page.
    pub fn fresh(&mut self) -> Cmd {
        self.n += 1;
        self.loading = true;
        self.done = false;
        self.ask(0)
    }

    fn ask(&self, offset: usize) -> Cmd {
        Cmd::History(HistoryAsk {
            n: self.n,
            kind: self.kind,
            text: self.query.clone(),
            offset,
            limit: PAGE,
        })
    }

    /// The next page, when the list is near its end and one is not already coming.
    pub fn more(&mut self, content_h: f32, view_h: f32) -> Option<Cmd> {
        if !self.loaded || self.done || self.loading || content_h - (self.scroll.off + view_h) > AHEAD {
            return None;
        }
        self.loading = true;
        Some(self.ask(self.rows.len()))
    }

    /// A page from the worker. The first page of a query replaces the rows (the old ones stay on
    /// screen until it comes); a later one is added under them.
    pub fn take(&mut self, p: HistoryPage) {
        if p.n != self.n {
            return;
        }
        if p.offset == 0 {
            self.rows = p.rows;
        } else if p.offset == self.rows.len() {
            self.rows.extend(p.rows);
        }
        if let Some((m, c)) = p.head {
            self.months = m;
            self.counts = c;
        }
        if let Some(h) = p.heat {
            self.heat = h;
        }
        self.plate_lb = p.plate_lb;
        self.done = p.done;
        self.loading = false;
        self.loaded = true;
    }

    /// Something is narrowing the list (Kotlin `anyFilterActive`).
    pub fn narrowed(&self) -> bool {
        !self.query.trim().is_empty() || self.kind != HistoryKind::All
    }
}

/// What a frame of History asked for.
#[derive(Default, Debug)]
pub struct Out {
    pub cmds: Vec<Cmd>,
    pub open: Option<i64>,
    /// A cardio row: its sheet (stage 5).
    pub open_cardio: Option<i64>,
    pub back: bool,
}

// The strip

/// What a day of the strip was.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Heat {
    /// A workout was finished that day.
    Lifted,
    /// Cardio and no workout.
    Cardio,
    /// A lifting day on the schedule, gone by with nothing done: an empty frame.
    Missed,
    /// A lifting day on the schedule, today or still to come: a lighter cell.
    Planned,
    /// A day of a holiday set, nothing done: a dot, never missed.
    Holiday,
    /// Nothing planned.
    Rest,
}

/// One day of the strip: what it was, and whether the schedule had lifting on it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Day {
    pub heat: Heat,
    pub planned: bool,
}

/// The first day of `d`'s month and of the month after it.
pub fn month_span(d: Date) -> (Date, Date) {
    let first = d.first_of_month();
    (first, d.last_of_month().tomorrow().unwrap_or(d))
}

/// Every day of `today`'s month, the 1st first (the owner: "it's of December", today is the cell
/// of its date, not the last one). `schedule` is the week as it stands now (Monday first, "" for
/// no lifting): the month is read against it, the only schedule the store keeps. A lifting day is
/// planned from today on, and before today from `first` (the first thing ever logged) on: a month
/// the app was not in use for owes nothing. A holiday's days are not planned.
pub fn heat(today: Date, lifted: &[Date], cardio: &[Date], schedule: Option<&[String; 7]>, first: Option<Date>, breaks: &[(Date, Date)]) -> Vec<Day> {
    let (from, to) = month_span(today);
    from.series(jiff::Span::new().days(1))
        .take_while(|d| *d < to)
        .map(|d| {
            let off = today::away(breaks, d);
            let planned = schedule.is_some_and(|s| !s[today::weekday(d)].is_empty()) && !off && (d >= today || first.is_some_and(|f| d >= f));
            let heat = if lifted.contains(&d) {
                Heat::Lifted
            } else if cardio.contains(&d) {
                Heat::Cardio
            } else if off {
                Heat::Holiday
            } else if planned && d < today {
                Heat::Missed
            } else if planned {
                Heat::Planned
            } else {
                Heat::Rest
            };
            Day { heat, planned }
        })
        .collect()
}

/// The strip's reading: the days lifted against the month's planned ones, "3 of 16 planned"; with
/// no schedule to hold it against, "9 workouts".
pub fn heat_words(days: &[Day]) -> String {
    let planned = days.iter().filter(|d| d.planned).count();
    let done = days.iter().filter(|d| d.heat == Heat::Lifted).count();
    if planned == 0 {
        return match done {
            0 => "No workouts".into(),
            1 => "1 workout".into(),
            n => format!("{n} workouts"),
        };
    }
    match days.iter().filter(|d| d.heat == Heat::Holiday).count() {
        0 => format!("{done} of {planned} planned"),
        n => format!("{done} of {planned} planned · {n} away"),
    }
}

/// A filled cell's colour (a planned and a missed day are frames and a holiday a dot, drawn by
/// the page).
fn heat_colour(h: Heat) -> crate::draw::Rgba {
    match h {
        Heat::Lifted => t::accent(),
        Heat::Cardio => t::accent().mix(t::ground(), 0.5),
        Heat::Planned | Heat::Missed | Heat::Rest | Heat::Holiday => t::track(),
    }
}

// Groups

/// Where a row sits on the page: the two newest weeks by name, then by month.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Group {
    ThisWeek,
    LastWeek,
    Month(i16, i8),
}

/// The group of a row done on `d` (weeks run Monday to Sunday).
pub fn group_of(d: Date, today: Date) -> Group {
    let monday = today.checked_sub(jiff::Span::new().days(today::weekday(today) as i64)).unwrap_or(today);
    let last = monday.checked_sub(jiff::Span::new().days(7)).unwrap_or(monday);
    if d >= monday {
        Group::ThisWeek
    } else if d >= last {
        Group::LastWeek
    } else {
        Group::Month(d.year(), d.month())
    }
}

/// A group's count as its heading says it, over the rows it holds: "3 sessions · 1 PR".
pub fn group_meta(sessions: i64, prs: i64) -> String {
    month_meta(&MonthCount { year: 0, month: 1, sessions, prs })
}

// Words

/// The line under the title (Kotlin `historyMeta`): "6 workouts and 1 cardio session since Sep
/// 2026"; zero reads as zero.
pub fn count_line(c: &HistoryCounts, tz: &TimeZone) -> String {
    let w = format!("{} {}", c.workouts, if c.workouts == 1 { "workout" } else { "workouts" });
    let k = format!("{} cardio {}", c.cardio, if c.cardio == 1 { "session" } else { "sessions" });
    let since = c.first_at.map_or(String::new(), |f| {
        let d = today::date_of(f, tz);
        format!(" since {} {}", today::MONTHS[d.month() as usize - 1], d.year())
    });
    format!("{w} and {k}{since}")
}

const MONTH_NAMES: [&str; 12] = [
    "January", "February", "March", "April", "May", "June", "July", "August", "September", "October",
    "November", "December",
];

/// A month's name: "October", or "October 2025" outside this year.
pub fn month_label(m: &MonthCount, this_year: i16) -> String {
    let name = MONTH_NAMES[m.month as usize - 1];
    if m.year == this_year { name.to_string() } else { format!("{name} {}", m.year) }
}

/// "13 sessions · 1 PR"; the PR clause only with one.
pub fn month_meta(m: &MonthCount) -> String {
    let mut s = format!("{} {}", m.sessions, if m.sessions == 1 { "session" } else { "sessions" });
    if m.prs > 0 {
        s.push_str(&format!(" · {} {}", m.prs, if m.prs == 1 { "PR" } else { "PRs" }));
    }
    s
}

/// Kotlin `compactLiftName`: brackets and leading equipment words dropped ("Barbell squat" reads
/// "squat", made "Squat" by its first capital kept as written).
pub fn compact_name(name: &str) -> String {
    const EQUIPMENT: [&str; 12] =
        ["barbell", "dumbbell", "db", "kb", "kettlebell", "cable", "ez-bar", "ez", "machine", "smith", "trap-bar", "landmine"];
    let mut plain = String::new();
    let mut depth = 0;
    for ch in name.chars() {
        match ch {
            '(' => depth += 1,
            ')' if depth > 0 => depth -= 1,
            _ if depth == 0 => plain.push(ch),
            _ => {}
        }
    }
    let words: Vec<&str> = plain.split(' ').filter(|w| !w.trim().is_empty()).collect();
    let kept: Vec<&str> = words.iter().copied().skip_while(|w| EQUIPMENT.contains(&w.to_lowercase().as_str())).collect();
    let mut out = if kept.is_empty() { words.join(" ") } else { kept.join(" ") };
    // Kotlin keeps the word as written; a lift named in lower case after its equipment word
    // ("DB row") would lead with "row": the row prints it with a capital.
    if let Some(f) = out.get(0..1)
        && kept.len() < words.len()
    {
        out = f.to_uppercase() + &out[1..];
    }
    out
}

/// A load as History and a workout's page print it: "5 plates" on the stack, "20 lb" otherwise.
pub fn load_words(lb: f64, unit: &str, plate_lb: f64) -> String {
    if ExerciseUnit::from_code(unit) == Some(ExerciseUnit::Plates) {
        relay_gym::units::format_plates(lb, plate_lb)
    } else {
        relay_gym::units::format_weight(lb)
    }
}

/// The heaviest set: "Squat 275 lb×5", "Wide lat pulldown 5 plates×12".
pub fn lead(top: &TopSet, plate_lb: f64) -> String {
    format!("{} {}×{}", compact_name(&top.name), load_words(top.weight_lb, &top.unit, plate_lb), top.reps)
}

/// The session type's marker as a row prints it ("Deload"), none for a normal workout.
pub fn marker(session_type: &str) -> Option<&'static str> {
    match session_type {
        "deload" => Some("Deload"),
        "test" => Some("Test"),
        "technique" => Some("Technique"),
        "first_back" => Some("First back"),
        _ => None,
    }
}

/// A workout row's second line: "52 min · Squat 275 lb×5".
pub fn workout_sub(w: &WorkoutRow, plate_lb: f64) -> String {
    let mut parts = vec![format!("{} min", w.duration_minutes.unwrap_or(0))];
    if let Some(top) = &w.top_set {
        parts.push(lead(top, plate_lb));
    }
    if let Some(m) = marker(&w.session.session_type) {
        parts.push(m.to_string());
    }
    parts.join(" · ")
}

/// A cardio entry's name: its type with a capital ("walk" reads "Walk").
pub fn cardio_name(c: &CardioRow) -> String {
    let words: Vec<String> = c
        .kind
        .split(['_', ' '])
        .filter(|w| !w.is_empty())
        .enumerate()
        .map(|(i, w)| if i == 0 { w[..1].to_uppercase() + &w[1..] } else { w.to_string() })
        .collect();
    words.join(" ")
}

/// "40 min · 4.2 mi · 9:31 /mi": the Cardio tab's own line (stage 5: miles shown, kilometres stored).
pub fn cardio_sub(c: &CardioRow) -> String {
    let e = relay_gym::cardio::CardioEntry { kind: c.kind.clone(), duration_min: c.duration_min as i32, distance_km: c.distance_km, ..Default::default() };
    crate::cardio::session_line(&e)
}

// Drawing

/// The page's top under the status bar (Kotlin: content padding 4).
fn top(cx: &Ctx) -> f32 {
    cx.c.inset_top + 4.0
}

/// Draw History. Returns the content's height.
pub fn page(cx: &mut Ctx, l: &mut Local, today: Date, tz: &TimeZone, out: &mut Out) -> f32 {
    let x = t::PAD;
    let w = crate::draw::WIDTH - 2.0 * t::PAD;
    let mut y = top(cx);
    // The top bar.
    let cy = y + open::BAR_H / 2.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, cy) {
        out.back = true;
    }
    if !l.search_open && open::bar_icon(cx, "search", "search", crate::draw::WIDTH - open::ICON_IN, cy) {
        l.search_open = true;
        cx.focus.take(SEARCH, &l.query, kit::Kb::Search);
    }
    y += open::BAR_H;
    if l.search_open {
        y = search(cx, l, x, w, y + 8.0, out);
    }
    // The head.
    y += 20.0;
    let ts = ty::title().size_to(42.0);
    cx.c.text("History", x, y, ts);
    y += ts.lh() + 8.0;
    let ms = ty::mono_xs();
    if l.loaded {
        cx.c.text_fit(&count_line(&l.counts, tz).to_uppercase(), x, y, w, ms);
    }
    y += ms.lh() + 28.0;
    let on = LENSES.iter().position(|k| k.0 == l.kind).unwrap_or(0);
    let words: Vec<&str> = LENSES.iter().map(|k| k.1).collect();
    let (th, hit) = open::tabs(cx, x, y, &words, on, "lens");
    y += th;
    if let Some(i) = hit
        && i != on
    {
        l.kind = LENSES[i].0;
        out.cmds.push(l.fresh());
    }
    if !l.loaded {
        return y + 56.0;
    }
    // This month, on the whole list only (a lens or a search is about its rows).
    if !l.narrowed() && !l.heat.is_empty() {
        y += 32.0;
        let ls = ty::mono_s();
        cx.c.text(&MONTH_NAMES[today.month() as usize - 1].to_uppercase(), x, y, ls);
        cx.c.text(&heat_words(&l.heat).to_uppercase(), x + w, y, ls.right());
        y += ls.lh() + 10.0;
        let n = l.heat.len() as f32;
        let cw = (w - HEAT_GAP * (n - 1.0)) / n;
        for (i, d) in l.heat.iter().enumerate() {
            let cx0 = x + i as f32 * (cw + HEAT_GAP);
            match d.heat {
                // Missed: the frame of a cell nothing filled, by shape as well as tone.
                Heat::Missed => cx.c.outline(cx0, y, cw, HEAT_H, 2.0, 1.25, t::CAP),
                // To come: the same frame in the accent, not a grey cell (the owner: "the planned
                // day less grey"); it fills when the day is lifted.
                Heat::Planned => cx.c.outline(cx0, y, cw, HEAT_H, 2.0, 1.25, t::accent()),
                Heat::Holiday => {
                    cx.c.rect(cx0, y, cw, HEAT_H, 2.0, t::track());
                    cx.c.circle(cx0 + cw / 2.0, y + HEAT_H / 2.0, 1.5, t::CAP);
                }
                h => cx.c.rect(cx0, y, cw, HEAT_H, 2.0, heat_colour(h)),
            }
            // Today: a dot under its cell, so the month reads as so far and still to come.
            if i + 1 == today.day() as usize {
                cx.c.circle(cx0 + cw / 2.0, y + HEAT_H + 5.0, 1.5, t::INK);
            }
        }
        cx.mark("heat", x, y, w, HEAT_H);
        y += HEAT_H + 7.0;
    }
    if l.rows.is_empty() {
        y += 40.0;
        let words = if l.narrowed() {
            "No sessions match. Clear a filter or the search."
        } else {
            "Finish a workout or log cardio and it shows up here."
        };
        // A sentence in the body's voice, as Train's empty answer reads.
        y += cx.c.para(words, x, y, w, crate::theme::ty::b_l().size_to(15.0).color(t::MUTED), 3);
        return y + 56.0;
    }
    // What the two named weeks hold, counted over the rows in hand: a week's heading says it,
    // and a month's heading counts only what is listed under it.
    let mut held: Vec<(Group, i16, i8, i64, i64)> = Vec::new();
    for r in &l.rows {
        let d = today::date_of(r.date(), tz);
        let g = group_of(d, today);
        if matches!(g, Group::Month(..)) {
            break;
        }
        let pr = i64::from(matches!(r, HistoryRow::Workout(w) if w.has_record));
        match held.iter_mut().find(|h| h.0 == g && h.1 == d.year() && h.2 == d.month()) {
            Some(h) => {
                h.3 += 1;
                h.4 += pr;
            }
            None => held.push((g, d.year(), d.month(), 1, pr)),
        }
    }
    let mut group: Option<Group> = None;
    let (view_top, view_bottom) = (-cx.c.dy - 200.0, -cx.c.dy + cx.c.h + 200.0);
    for r in &l.rows {
        let d = today::date_of(r.date(), tz);
        let g = group_of(d, today);
        if group != Some(g) {
            group = Some(g);
            y += 40.0;
            let (label, meta) = match g {
                Group::ThisWeek | Group::LastWeek => {
                    let (n, prs) = held.iter().filter(|h| h.0 == g).fold((0, 0), |a, h| (a.0 + h.3, a.1 + h.4));
                    (if g == Group::ThisWeek { "This week".to_string() } else { "Last week".to_string() }, group_meta(n, prs))
                }
                Group::Month(year, month) => {
                    let mc = l.months.iter().find(|m| m.year == year && m.month == month).copied().unwrap_or(MonthCount { year, month, sessions: 0, prs: 0 });
                    // Less what the weeks above already list of this month.
                    let (n, prs) = held.iter().filter(|h| h.1 == year && h.2 == month).fold((0, 0), |a, h| (a.0 + h.3, a.1 + h.4));
                    let rest = MonthCount { sessions: (mc.sessions - n).max(0), prs: (mc.prs - prs).max(0), ..mc };
                    (month_label(&mc, today.year()), month_meta(&rest))
                }
            };
            let ls = ty::mono_s();
            cx.c.text(&label.to_uppercase(), x, y, ls);
            cx.c.text(&meta.to_uppercase(), x + w, y, ls.right());
            y += ls.lh() + 8.0;
        }
        let h = row_h(cx.c, r, l.plate_lb);
        // Only rows near the screen are drawn; every row still takes its place.
        if y + h >= view_top && y <= view_bottom {
            row(cx, r, d, x, y, w, h, l.plate_lb, out);
        }
        y += h;
    }
    y + 56.0
}

/// The search line under the bar: the glyph, the field ("Day, lift or note"), a close, a rule.
fn search(cx: &mut Ctx, l: &mut Local, x: f32, w: f32, y: f32, out: &mut Out) -> f32 {
    let h = 44.0;
    let cy = y + h / 2.0;
    cx.c.icon("search", x + 9.0, cy, 18.0, t::MUTED);
    let fx = x + 18.0 + 12.0;
    let fw = w - 30.0 - 22.0 - 12.0;
    let bs = ty::body();
    let focused = cx.focus.is(SEARCH);
    let shown = if focused { cx.focus.text.clone() } else { l.query.clone() };
    if shown.is_empty() {
        cx.c.text("Day, lift or note", fx, cy - bs.lh() / 2.0, bs.color(t::MUTED));
    } else {
        cx.c.text_fit(&shown, fx, cy - bs.lh() / 2.0, fw, bs);
    }
    if focused {
        let before: String = shown.chars().take(cx.focus.caret()).collect();
        kit::caret(cx, &before, fx, cy - bs.lh() / 2.0, bs.lh(), bs);
    }
    cx.mark(SEARCH, fx, y, fw, h);
    kit::field(cx, SEARCH, [fx, y, fw, h], &l.query, kit::Kb::Search);
    // The keyboard's Search key puts it away (Kotlin `onSearch = clearFocus`).
    if cx.focus.entered(SEARCH) {
        cx.focus.blur();
    }
    if open::bar_icon(cx, "close", "close-search", x + w - 11.0, cy) {
        l.search_open = false;
        cx.focus.blur();
        if !l.query.is_empty() {
            l.query.clear();
            out.cmds.push(l.fresh());
        }
    }
    cx.c.rect(x, y + h, w, 1.0, 0.0, t::RULE);
    y + h + 1.0
}

/// Typing in the search: a new query on each change.
pub fn typed(l: &mut Local, focus: &kit::Focus) -> Option<Cmd> {
    if focus.is(SEARCH) && focus.text != l.query {
        l.query = focus.text.clone();
        return Some(l.fresh());
    }
    None
}

/// The strip's cells: their height and the space between two.
const HEAT_H: f32 = 22.0;
const HEAT_GAP: f32 = 3.0;

/// The text column's width: the row less the date column, the bars and their gaps.
const TEXT_W: f32 = crate::draw::WIDTH - 2.0 * t::PAD - 34.0 - 14.0 - 14.0 - 64.0;

/// A row's second line, wrapped as Kotlin's `Text` wraps it (no line limit; three here).
fn sub_lines(c: &mut crate::draw::Canvas, r: &HistoryRow, plate_lb: f64) -> Vec<String> {
    let sub = match r {
        HistoryRow::Workout(w) => workout_sub(w, plate_lb),
        HistoryRow::Cardio(c) => cardio_sub(c),
    };
    // One line, fitted where it is drawn: a long top lift never wraps, so same-kind rows keep
    // even gaps.
    let _ = c;
    vec![sub]
}

/// A row's height: the text column (the name, its second line, a cardio note) or the date
/// column, padded 11 above and below, 48 at least.
fn row_h(c: &mut crate::draw::Canvas, r: &HistoryRow, plate_lb: f64) -> f32 {
    let text = ty::row_title().lh() + 2.0 + ty::body_s().lh() * sub_lines(c, r, plate_lb).len().max(1) as f32
        + match r {
            HistoryRow::Cardio(c) if c.note.as_deref().is_some_and(|n| !n.trim().is_empty()) => 2.0 + ty::mono_xs().lh(),
            _ => 0.0,
        };
    let date = ty::mono_xs().lh() + ty::figure_s().lh();
    text.max(date).max(28.0).max(48.0 - 22.0) + 22.0
}

#[allow(clippy::too_many_arguments)]
fn row(cx: &mut Ctx, r: &HistoryRow, d: Date, x: f32, y: f32, w: f32, h: f32, plate_lb: f64, out: &mut Out) {
    let inner = h - 22.0;
    let top = y + 11.0;
    let pressed = cx.pressed(x - t::PAD, y, w + 2.0 * t::PAD, h);
    if pressed {
        cx.c.rect(x - 8.0, y + 2.0, w + 16.0, h - 4.0, t::TILE_R, t::WASH);
    }
    // The date column, 34 wide.
    let (ws, ds) = (ty::mono_xs(), ty::figure_s());
    let dh = ws.lh() + ds.lh();
    let dy = top + (inner - dh) / 2.0;
    cx.c.text(&today::SHORT[today::weekday(d)].to_uppercase(), x, dy, ws);
    cx.c.text(&d.day().to_string(), x, dy + ws.lh(), ds);
    let tx = x + 34.0 + 14.0;
    let bars_w = 64.0;
    // A workout with nothing to hold its lifts against (the first of each) draws no bars, and no
    // bare baseline either: its words take the room.
    let compared = match r {
        HistoryRow::Workout(wr) => wr.lifts.iter().any(|l| l.pct.is_some()),
        HistoryRow::Cardio(_) => true,
    };
    let tw = if compared { TEXT_W.min(w - 34.0 - 14.0 - 14.0 - bars_w) } else { w - 34.0 - 14.0 };
    let (ns, ss) = (ty::row_title(), ty::body_s());
    let (name, note, pr) = match r {
        HistoryRow::Workout(wr) => (wr.name.clone(), None, wr.has_record),
        HistoryRow::Cardio(c) => (cardio_name(c), c.note.clone().filter(|n| !n.trim().is_empty()), false),
    };
    let sub = sub_lines(cx.c, r, plate_lb);
    let th = ns.lh() + 2.0 + ss.lh() * sub.len().max(1) as f32 + note.as_ref().map_or(0.0, |_| 2.0 + ws.lh());
    let mut ty0 = top + (inner - th) / 2.0;
    let tag_w = if pr { kit::tag_size(cx.c, "PR").0 + 8.0 } else { 0.0 };
    let nw = cx.c.text_fit(&name, tx, ty0, tw - tag_w, ns);
    if pr {
        kit::tag(cx.c, tx + nw + 8.0, ty0 + (ns.lh() - kit::tag_h()) / 2.0, "PR");
    }
    ty0 += ns.lh() + 2.0;
    for line in &sub {
        cx.c.text_fit(line, tx, ty0, tw, ss);
        ty0 += ss.lh();
    }
    if let Some(n) = note {
        cx.c.text_fit(&n.trim().to_uppercase(), tx, ty0 + 2.0, tw, ws);
    }
    let bx = x + w - bars_w;
    let by = top + (inner - 28.0) / 2.0;
    match r {
        HistoryRow::Workout(wr) => {
            if compared {
                let deltas: Vec<Option<f64>> = wr.lifts.iter().map(|l| l.pct).collect();
                open::delta_bars(cx.c, bx, by, bars_w, 28.0, &deltas);
            }
            cx.mark(format!("row:{}", wr.session.id), x, y, w, h);
            if cx.tap(x - t::PAD, y, w + 2.0 * t::PAD, h) {
                out.open = Some(wr.session.id);
            }
        }
        HistoryRow::Cardio(c) => {
            cx.c.icon("pulse", bx + bars_w - 9.0, by + 14.0, 18.0, t::MUTED);
            cx.mark(format!("cardio:{}", c.id), x, y, w, h);
            if cx.tap(x - t::PAD, y, w + 2.0 * t::PAD, h) {
                out.open_cardio = Some(c.id);
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_count_line_and_month_heads_read_as_kotlin() {
        let tz = TimeZone::UTC;
        let sep = crate::seed::at(jiff::civil::date(2026, 9, 29), jiff::civil::Time::midnight(), &tz);
        let c = HistoryCounts { workouts: 6, cardio: 1, first_at: Some(sep) };
        assert_eq!(count_line(&c, &tz), "6 workouts and 1 cardio session since Sep 2026");
        assert_eq!(count_line(&HistoryCounts::default(), &tz), "0 workouts and 0 cardio sessions");
        let oct = MonthCount { year: 2026, month: 10, sessions: 5, prs: 1 };
        assert_eq!((month_label(&oct, 2026).as_str(), month_meta(&oct).as_str()), ("October", "5 sessions · 1 PR"));
        let old = MonthCount { year: 2025, month: 3, sessions: 1, prs: 0 };
        assert_eq!((month_label(&old, 2026).as_str(), month_meta(&old).as_str()), ("March 2025", "1 session"));
    }

    #[test]
    fn the_strip_reads_the_month_against_the_schedule() {
        use jiff::civil::date;
        let today = date(2026, 12, 4); // a Friday
        let sched: [String; 7] = ["a", "", "b", "", "a", "", "b"].map(String::from); // Mon Wed Fri Sun
        // The owner's month: one workout, today, the first thing on record.
        let h = heat(today, &[today], &[], Some(&sched), Some(today), &[]);
        assert_eq!(h.len(), 31, "every day of December");
        let at = |h: &[Day], n: i8| h[n as usize - 1];
        assert_eq!(at(&h, 4), Day { heat: Heat::Lifted, planned: true }, "today is the fourth cell");
        assert_eq!(at(&h, 2), Day { heat: Heat::Rest, planned: false }, "a Wednesday before the first thing logged owes nothing");
        assert_eq!(at(&h, 6), Day { heat: Heat::Planned, planned: true }, "Sunday is still to come");
        assert_eq!(at(&h, 5), Day { heat: Heat::Rest, planned: false });
        // Fri 4, 11, 18, 25; Sun 6, 13, 20, 27; Mon 7, 14, 21, 28; Wed 9, 16, 23, 30.
        assert_eq!(heat_words(&h), "1 of 16 planned");
        // Later in the month: a planned day gone by is missed, cardio shows, a workout on a rest day counts.
        let today = date(2026, 12, 15);
        let lifted = [date(2026, 12, 4), date(2026, 12, 7), date(2026, 12, 8), date(2026, 12, 11)];
        let cardio = [date(2026, 12, 9), date(2026, 12, 11), date(2026, 12, 12)];
        let h = heat(today, &lifted, &cardio, Some(&sched), Some(date(2026, 12, 4)), &[]);
        assert_eq!(at(&h, 6), Day { heat: Heat::Missed, planned: true }, "a planned Sunday with nothing done");
        assert_eq!(at(&h, 8), Day { heat: Heat::Lifted, planned: false }, "a workout on a rest day is red");
        assert_eq!(at(&h, 9), Day { heat: Heat::Cardio, planned: true }, "cardio on a missed lifting day shows the cardio");
        assert_eq!(at(&h, 11), Day { heat: Heat::Lifted, planned: true }, "lifting wins over cardio the same day");
        assert_eq!(at(&h, 12), Day { heat: Heat::Cardio, planned: false });
        assert_eq!(at(&h, 15), Day { heat: Heat::Rest, planned: false }, "today, a Tuesday");
        assert_eq!(at(&h, 16), Day { heat: Heat::Planned, planned: true });
        assert_eq!(heat_words(&h), "4 of 16 planned");
        // No schedule to hold it against: the workouts are counted.
        assert_eq!(heat_words(&heat(today, &lifted, &cardio, None, Some(today), &[])), "4 workouts");
        assert_eq!(heat_words(&heat(today, &[], &[], None, None, &[])), "No workouts");
        // Nothing logged yet: the days to come are planned, the ones gone by are not owed.
        let h = heat(date(2026, 12, 4), &[], &[], Some(&sched), None, &[]);
        assert_eq!((at(&h, 2).heat, at(&h, 4).heat, heat_words(&h)), (Heat::Rest, Heat::Planned, "0 of 16 planned".to_string()));
        assert_eq!(heat(date(2027, 2, 10), &[], &[], None, None, &[]).len(), 28);
    }

    #[test]
    fn a_holiday_is_away_not_missed() {
        use jiff::civil::date;
        let today = date(2026, 12, 20);
        let sched: [String; 7] = std::array::from_fn(|i| if [0, 1, 3, 4].contains(&i) { "x".into() } else { String::new() });
        let first = date(2026, 10, 1);
        let lifted = [date(2026, 12, 1), date(2026, 12, 17)];
        let plain = heat(today, &lifted, &[], Some(&sched), Some(first), &[]);
        let away = heat(today, &lifted, &[], Some(&sched), Some(first), &[(date(2026, 12, 2), date(2026, 12, 15))]);
        let at = |h: &[Day], n: i8| h[n as usize - 1];
        assert_eq!(at(&plain, 3), Day { heat: Heat::Missed, planned: true });
        assert_eq!(at(&away, 3), Day { heat: Heat::Holiday, planned: false }, "a planned day away is not missed");
        assert_eq!(at(&away, 6), Day { heat: Heat::Holiday, planned: false }, "a rest day away is away too");
        assert_eq!(at(&away, 17), Day { heat: Heat::Lifted, planned: true });
        let planned = |h: &[Day]| h.iter().filter(|d| d.planned).count();
        assert_eq!(planned(&away), planned(&plain) - 8, "two weeks of four lifting days off the count");
        assert!(heat_words(&away).ends_with("· 14 away"), "{}", heat_words(&away));
    }

    #[test]
    fn rows_group_by_the_two_newest_weeks_then_by_month() {
        use jiff::civil::date;
        let today = date(2026, 12, 2); // a Wednesday
        assert_eq!(group_of(today, today), Group::ThisWeek);
        assert_eq!(group_of(date(2026, 11, 30), today), Group::ThisWeek, "Monday starts the week, across the month's end");
        assert_eq!(group_of(date(2026, 11, 29), today), Group::LastWeek);
        assert_eq!(group_of(date(2026, 11, 23), today), Group::LastWeek);
        assert_eq!(group_of(date(2026, 11, 22), today), Group::Month(2026, 11));
        assert_eq!(group_meta(2, 1), "2 sessions · 1 PR");
        assert_eq!(group_meta(1, 0), "1 session");
    }

    #[test]
    fn the_lead_names_the_heaviest_set_in_plates_or_pounds() {
        assert_eq!(compact_name("Barbell back squat (high bar)"), "Back squat");
        assert_eq!(compact_name("DB row"), "Row");
        assert_eq!(compact_name("Wide lat pulldown"), "Wide lat pulldown");
        let top = |name: &str, lb, unit: &str| TopSet {
            exercise_id: String::new(), name: name.into(), weight_text: String::new(), weight_lb: lb, reps: 12, unit: unit.into(),
        };
        assert_eq!(lead(&top("Wide lat pulldown", 75.0, "plates"), 15.0), "Wide lat pulldown 5 plates×12");
        assert_eq!(lead(&top("DB row", 20.0, "db"), 15.0), "Row 20 lb×12");
    }

    #[test]
    fn a_cardio_row_says_time_distance_and_pace() {
        let c = CardioRow { id: 1, date: 0, kind: "run".into(), duration_min: 40, distance_km: Some(6.76), note: None };
        assert_eq!((cardio_name(&c).as_str(), cardio_sub(&c).as_str()), ("Run", "40 min · 4.2 mi · 9:31 /mi"));
    }
}

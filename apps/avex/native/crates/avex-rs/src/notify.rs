//! The notifications feed: the page behind Train's bell, as the Kotlin app had it
//! (`ui/notifications/NotificationsScreen.kt`, golden `notifications-feed.png`), holding what the
//! coach section of Train held in Relay design 48. One list since 2026-12-05 (the owner: "I don't
//! like the fact that notifications are separated in sections"), in the order of what a row asks
//! of you ([`feed`]): the decisions first (the check-in), then what the coach did this week (each
//! change with Undo, the days left of its watch or how it ended; the gear advice), then the cardio
//! it planned (`cardio::planned_feed`, which the Cardio tab no longer draws: a row logs against
//! its plan, a done one opens what was logged), then the standing readings (the block and its
//! deload, the way into the Coach page). [`groups`] still words the rows by where they come from,
//! and the line under the title counts what needs you and the coach's changes. A decision made right here carries
//! its verb as a small outlined key; a row that goes somewhere carries a chevron.
//!
//! What the page says is worked out by [`groups`] from the store's reads, a pure function the
//! tests read; [`page`] only draws it. The bell's count is [`waiting`].

use crate::coach::{self as co};
use crate::draw::{Rgba, WIDTH};
use crate::kit::{self, Col, Ctx};
use crate::open;
use crate::theme::{self as t, ty, upper};
use crate::today::{CardioData, CoachData};
use relay_gym::avex::PlannedState;

/// What a tap on the feed asked for.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Act {
    /// The check-in sheet.
    Checkin,
    /// The Coach page.
    Coach,
    /// The Gear page.
    Gear,
    /// Put this change back.
    Undo(i64),
    /// The Cardio tab.
    Cardio,
    /// The log sheet against this planned session (its `uid`).
    LogPlanned(String),
    /// A logged cardio session's sheet.
    OpenCardio(i64),
}

/// What sits at a row's right.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum End {
    /// A decision made here: its verb on a small outlined key.
    Key(&'static str, Act),
    /// The row goes somewhere.
    Chevron,
    /// A reading in mono capitals ("9 days left", "Held"), in the accent when `true`.
    Word(String, bool),
    None,
}

/// One row of the feed.
#[derive(Clone, Debug, PartialEq)]
pub struct Row {
    /// The row's name for tests and screenshots (`checkin`, `change:12`, `advice`).
    pub mark: String,
    pub glyph: &'static str,
    /// The glyph is in the accent: the row needs you.
    pub hot: bool,
    pub title: String,
    pub detail: String,
    pub end: End,
    /// Where a tap on the row itself goes.
    pub goes: Option<Act>,
    /// The block's meter under the words (empty: none).
    pub meter: Vec<Rgba>,
}

/// One group: its label, the reading at its right, its rows.
#[derive(Clone, Debug, PartialEq)]
pub struct Group {
    pub label: &'static str,
    pub count: String,
    pub rows: Vec<Row>,
}

pub const NEEDS_YOU: &str = "Needs you";
pub const COACH: &str = "Coach · this week";
pub const CARDIO: &str = "Cardio · planned";

/// The page with nothing on it: one plain line saying what lands here.
pub const EMPTY: &str = "Nothing waiting on you · the coach's changes and your check-in land here";

fn row(mark: impl Into<String>, glyph: &'static str, title: impl Into<String>, detail: impl Into<String>) -> Row {
    Row { mark: mark.into(), glyph, hot: false, title: title.into(), detail: detail.into(), end: End::None, goes: None, meter: Vec::new() }
}

/// The feed's groups, in order, empty ones left out. `offer`: the check-in is still due today.
pub fn groups(coach: Option<&CoachData>, cardio: Option<&CardioData>, offer: bool) -> Vec<Group> {
    let mut out = Vec::new();
    if offer {
        out.push(Group {
            label: NEEDS_YOU,
            count: "1".into(),
            rows: vec![Row {
                hot: true,
                end: End::Key("Check in", Act::Checkin),
                ..row("checkin", "pulse", "Today's check-in", "Sleep, soreness, stress, drive. Shapes today's targets.")
            }],
        });
    }
    if let Some(d) = coach {
        out.push(Group { label: COACH, count: co::count_words(d), rows: coach_rows(d) });
    }
    if let Some(f) = cardio.and_then(|c| crate::cardio::planned_feed(&c.week)) {
        out.push(cardio_group(&f));
    }
    out
}

/// What the coach did this week: each change, or why there was none; the gear advice; the block;
/// the way into its page.
fn coach_rows(d: &CoachData) -> Vec<Row> {
    let mut rows = Vec::new();
    let changes = co::week_rows(d);
    for c in &changes {
        let end = match co::trail(c, d) {
            co::Trail::Undo => End::Key("Undo", Act::Undo(c.id)),
            co::Trail::Days(1) => End::Word("1 day left".into(), false),
            co::Trail::Days(n) => End::Word(format!("{n} days left"), false),
            co::Trail::Word(w) => End::Word(w.into(), w == "Held"),
            co::Trail::None => End::None,
        };
        rows.push(Row { end, goes: Some(Act::Coach), ..row(format!("change:{}", c.id), "dumbbell", co::row_title(c), co::row_line(c)) });
    }
    if changes.is_empty() {
        let title = if d.week.is_some() { "No changes this week" } else { "Not read yet" };
        rows.push(Row { end: End::Chevron, goes: Some(Act::Coach), ..row("coach-zero", "dumbbell", title, co::zero_line(d)) });
    }
    if let Some(a) = &d.advice {
        let (head, line) = co::advice_words(a);
        rows.push(Row { end: End::Chevron, goes: Some(Act::Gear), ..row("advice", "wrench", head, line) });
    }
    if let Some((left, right)) = co::block_words(d) {
        // A deload week already has its change's row above, named "Deload week": the block's row
        // leads with where the block is.
        let (title, detail) = if left == "Deload week" { (right, left) } else { (left, right) };
        rows.push(Row { meter: co::block_cells(d), goes: Some(Act::Coach), ..row("block", "history", title, detail) });
    }
    // With a change on the page its row already goes there, but says so nowhere: one plain way in.
    if !changes.is_empty() {
        rows.push(Row { end: End::Chevron, goes: Some(Act::Coach), ..row("coach", "note", "What the coach read", "This week's fatigue and readiness, and every call so far.") });
    }
    rows
}

/// The cardio the coach planned this week, in the Cardio tab's words: each session with how it
/// went, the finishers in one row. Today's carries "Log" on a key; any other logs against its plan
/// by a tap, and one already done opens what was logged.
fn cardio_group(f: &crate::cardio::PlannedFeed) -> Group {
    let mut rows: Vec<Row> = f
        .rows
        .iter()
        .map(|n| {
            let p = &n.plan;
            let log = Act::LogPlanned(p.uid.clone());
            let (day, end) = match p.state {
                PlannedState::Today => ("Today", End::Key("Log", log.clone())),
                _ => (n.day.as_str(), End::Word(n.tag.into(), false)),
            };
            let goes = match p.logged {
                Some(id) => Act::OpenCardio(id),
                None => log,
            };
            Row { end, goes: Some(goes), ..row(format!("planned:{}", p.uid), "pulse", format!("{day} · {}", n.title), n.line.clone()) }
        })
        .collect();
    if let Some(line) = &f.finishers {
        rows.push(Row { goes: Some(Act::Cardio), ..row("finishers", "pulse", "Finishers", line.clone()) });
    }
    Group { label: CARDIO, count: f.heading.clone(), rows }
}

/// The count on Train's bell: the check-in while it is due, and what the coach did since the feed
/// was last opened (each change of this week, and the gear advice). A week it held, the block and
/// the planned cardio are the page's standing readings, not news, and never count.
pub fn waiting(coach: Option<&CoachData>, seen: Option<i64>, offer: bool) -> usize {
    let mut n = usize::from(offer);
    let Some(d) = coach else { return n };
    let Some(w) = &d.week else { return n };
    let new = |at: Option<i64>| seen.is_none_or(|s| at.unwrap_or(w.ran_at) > s);
    n += w.changes.iter().filter(|c| c.kind != "gear_advice" && new(c.applied_at)).count();
    if d.advice.is_some() {
        let at = w.changes.iter().find(|c| Some(c.id) == d.advice_change).map(|c| c.applied_at.unwrap_or(w.ran_at));
        n += usize::from(new(at));
    }
    n
}

/// The page's mono line under its title: "1 NEEDS YOU · 2 COACH CHANGES", honest at zero. (The
/// planned cardio's count is not said: each of its rows reads Done or what is to come, and the
/// line fits the page.)
pub fn meta(groups: &[Group]) -> String {
    let needs = groups.iter().find(|g| g.label == NEEDS_YOU).map_or(0, |g| g.rows.len());
    let needs = if needs == 0 { "Nothing needs you".to_string() } else { format!("{needs} needs you") };
    match groups.iter().find(|g| g.label == COACH) {
        Some(g) => format!("{needs} · {}", coach_count(&g.count)),
        None => needs,
    }
}

/// The feed as it is listed: every group's rows as one list, what asks for you first and the
/// standing readings last (the block, the way into the Coach page, the finishers).
pub fn feed(groups: &[Group]) -> Vec<&Row> {
    let rank = |r: &Row| match r.mark.as_str() {
        "checkin" => 0,
        "block" => 4,
        "coach" => 5,
        "finishers" => 3,
        m if m.starts_with("planned:") => 2,
        _ => 1,
    };
    let mut rows: Vec<&Row> = groups.iter().flat_map(|g| g.rows.iter()).collect();
    rows.sort_by_key(|r| rank(r));
    rows
}

/// The coach group's count as the meta line says it: "2 changes" reads "2 coach changes", "No
/// changes" reads "no coach changes".
fn coach_count(count: &str) -> String {
    let c = count.to_lowercase();
    match c.strip_suffix("changes").or_else(|| c.strip_suffix("change")) {
        Some(n) => format!("{n}coach {}", if c.ends_with("changes") { "changes" } else { "change" }),
        None => format!("coach: {c}"),
    }
}

/// The page's own state.
#[derive(Default)]
pub struct Local {
    pub scroll: crate::ui::Scroll,
}

/// What the page asked for.
#[derive(Default)]
pub struct Out {
    pub back: bool,
    pub act: Option<Act>,
}

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;
/// A row's glyph and where its words start.
const GLYPH: f32 = 20.0;
const TEXT_IN: f32 = 34.0;
/// Between two rows.
const ROW_GAP: f32 = 24.0;

/// Draw the page. Returns its height.
pub fn page(cx: &mut Ctx, groups: &[Group], out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    y += open::BAR_H + 26.0;
    let ts = open::ty::title().size_to(42.0);
    cx.c.text("Notifications", X, y, ts);
    y += ts.lh() + 8.0;
    cx.c.text_fit(&upper(&meta(groups)), X, y, W, ty::lab_s());
    y += ty::lab_s().lh() + 32.0;
    if groups.is_empty() {
        // An inbox has no shape to draw at zero: one plain line says what fills it.
        return y + cx.c.para(&upper(EMPTY), X, y, W, ty::lab_s(), 3) + 40.0;
    }
    let mut col = Col { x: X, w: W, y };
    for (ri, r) in feed(groups).into_iter().enumerate() {
        if ri > 0 {
            col.gap(ROW_GAP);
        }
        if let Some(a) = one(cx, &mut col, r) {
            out.act = Some(a);
        }
    }
    col.y + 64.0
}

/// One row: its glyph, the line and its one reading under it, then its key, its chevron or its
/// word. Returns what was tapped.
fn one(cx: &mut Ctx, col: &mut Col, r: &Row) -> Option<Act> {
    let title = ty::t_l().size_to(17.0);
    let detail = ty::b_m().size_to(13.0).color(t::MUTED);
    let word = ty::lab_m();
    let key = ty::t_s().size_to(14.0);
    let y0 = col.y;
    let right = col.x + col.w;
    // What the end takes from the words' width.
    let end_w = match &r.end {
        End::Key(v, _) => cx.c.measure(v, key) + 26.0 + 12.0,
        End::Chevron => 28.0,
        End::Word(w, _) => cx.c.measure(&upper(w), word) + 12.0,
        End::None => 0.0,
    };
    let tx = col.x + TEXT_IN;
    let tw = col.w - TEXT_IN - end_w;
    cx.c.icon(r.glyph, col.x + GLYPH / 2.0, y0 + title.lh() / 2.0, GLYPH, if r.hot { t::accent() } else { t::MUTED });
    col.y += cx.c.para(&r.title, tx, col.y, tw, title, 2);
    if !r.detail.is_empty() {
        col.y += 3.0;
        let d = ended_on_a_word(cx.c, &r.detail, tw, detail, 4);
        col.y += cx.c.para(&d, tx, col.y, tw, detail, 4);
    }
    if !r.meter.is_empty() {
        col.y += 12.0;
        kit::meter(cx.c, tx, col.y, col.w - TEXT_IN, 4.0, 8.0, &r.meter);
        col.y += 4.0;
    }
    let h = col.y - y0;
    let mut act = None;
    match &r.end {
        End::Key(v, a) => {
            let ((kw, kh), tapped) = kit::pill(cx, right, y0 - 2.0, v, key);
            let name = match a {
                Act::Undo(id) => format!("undo:{id}"),
                _ => format!("key:{}", r.mark),
            };
            cx.mark(name, right - kw, y0 - 2.0, kw, kh);
            if tapped {
                act = Some(a.clone());
            }
        }
        End::Chevron => cx.c.icon("chevron-right", right - 8.0, y0 + title.lh() / 2.0, 18.0, t::CAP),
        End::Word(w, hot) => {
            let s = word.right().color(if *hot { t::accent() } else { t::CAP });
            cx.c.text(&upper(w), right, y0 + (title.lh() - s.lh()) / 2.0, s);
        }
        End::None => {}
    }
    // The row itself, when it goes somewhere: its words' width beside a key, the whole row else.
    if let Some(a) = &r.goes {
        let w = if matches!(r.end, End::Key(..)) { TEXT_IN + tw } else { col.w };
        if cx.pressed(col.x, y0 - ROW_GAP / 2.0, w, h + ROW_GAP) {
            cx.c.rect(col.x - 8.0, y0 - 6.0, w + 16.0, h + 12.0, t::TILE_R, t::WASH);
        }
        cx.mark(r.mark.clone(), col.x, y0, w, h);
        if act.is_none() && cx.tap(col.x, y0 - ROW_GAP / 2.0, w, h + ROW_GAP) {
            act = Some(a.clone());
        }
    } else {
        cx.mark(r.mark.clone(), col.x, y0, col.w, h);
    }
    act
}

/// `s` as it fits in `lines` lines of `w`: whole, or cut after its last word that fits, with "…".
/// Never mid-word ("Changing the rep rang…").
fn ended_on_a_word(c: &mut crate::draw::Canvas, s: &str, w: f32, style: crate::draw::Text, lines: usize) -> String {
    if c.wrap(s, w, style, usize::MAX).len() <= lines {
        return s.to_string();
    }
    let words: Vec<&str> = s.split(' ').collect();
    for n in (1..words.len()).rev() {
        let cut = format!("{}…", words[..n].join(" ").trim_end_matches([',', ';', ':', '.', ' ']));
        if c.wrap(&cut, w, style, usize::MAX).len() <= lines {
            return cut;
        }
    }
    s.to_string()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_feed_is_one_list_with_what_asks_first_and_the_standing_readings_last() {
        let r = |m: &str| row(m, "pulse", m, "");
        let groups = vec![
            Group { label: NEEDS_YOU, count: "1".into(), rows: vec![r("checkin")] },
            Group { label: COACH, count: "2 changes".into(), rows: vec![r("change:1"), r("change:2"), r("advice"), r("block"), r("coach")] },
            Group { label: CARDIO, count: "1 to come".into(), rows: vec![r("planned:a"), r("planned:b"), r("finishers")] },
        ];
        let marks: Vec<&str> = feed(&groups).iter().map(|r| r.mark.as_str()).collect();
        assert_eq!(marks, ["checkin", "change:1", "change:2", "advice", "planned:a", "planned:b", "finishers", "block", "coach"]);
        assert_eq!(meta(&groups), "1 needs you · 2 coach changes");
        assert_eq!(meta(&groups[2..]), "Nothing needs you");
    }
}

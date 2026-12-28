//! The notifications feed, behind Train's bell and its status line: what needs him first (the only
//! thing the app cannot do for him is buy dumbbells), then what the coach changed in the last four
//! weeks, newest first, each with Undo until it has been trained, then how it
//! ended. Nothing else lands here: since 2026-12-28 the check-in, the planned cardio, the
//! block's meter and the way into the Coach page are gone, as none of them asked anything of him.
//!
//! What the page says is worked out by [`feed`] from the store's reads, a pure function the tests
//! read; [`page`] only draws it. The bell's count is [`waiting`], Train's line [`status`].

use crate::coach::{self as co};
use crate::draw::WIDTH;
use crate::kit::{self, Col, Ctx};
use crate::open;
use crate::theme::{self as t, ty, upper};
use crate::today::CoachData;

/// What a tap on the feed asked for.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Act {
    /// The Gear page.
    Gear,
    /// Put this change back.
    Undo(i64),
}

/// What sits at a row's right.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum End {
    /// A decision made here: its verb on a small outlined key.
    Key(&'static str, Act),
    /// The row goes somewhere.
    Chevron,
    /// How it ended, in mono capitals ("Worked", "Put back").
    Word(String),
    None,
}

/// One row of the feed.
#[derive(Clone, Debug, PartialEq)]
pub struct Row {
    /// The row's name for tests and screenshots (`change:12`, `advice`).
    pub mark: String,
    pub glyph: &'static str,
    /// The glyph is in the accent: the row needs you.
    pub hot: bool,
    pub title: String,
    pub detail: String,
    pub end: End,
    /// Where a tap on the row itself goes.
    pub goes: Option<Act>,
}

/// The page with nothing on it: one plain line saying what lands here.
pub const EMPTY: &str = "Nothing needs you. What the app changes in your plan lands here, with a way to undo it.";

/// How far back the feed goes, and the most changes it lists.
const DAYS: i64 = 28;
const MOST: usize = 12;

fn row(mark: impl Into<String>, glyph: &'static str, title: impl Into<String>, detail: impl Into<String>) -> Row {
    Row { mark: mark.into(), glyph, hot: false, title: title.into(), detail: detail.into(), end: End::None, goes: None }
}

/// The coach's changes the feed lists, newest first.
fn changes(d: &CoachData) -> Vec<&relay_gym::avex::CoachChange> {
    let mut v: Vec<_> = d.record.iter().flat_map(|w| &w.changes)
        .filter(|c| c.kind != "gear_advice" && c.applied_at.is_some_and(|a| a > d.now - DAYS * 86_400_000)).collect();
    v.sort_by_key(|c| std::cmp::Reverse((c.applied_at, c.id)));
    v.truncate(MOST);
    v
}

/// The feed's rows: what needs him, then the changes.
pub fn feed(d: Option<&CoachData>) -> Vec<Row> {
    let Some(d) = d else { return Vec::new() };
    let mut rows = Vec::new();
    if let Some(a) = &d.advice {
        let (head, line) = co::advice_words(a);
        rows.push(Row { hot: true, end: End::Chevron, goes: Some(Act::Gear), ..row("advice", "wrench", head, line) });
    }
    for c in changes(d) {
        let end = match co::trail(c, d) {
            co::Trail::Undo => End::Key("Undo", Act::Undo(c.id)),
            co::Trail::Word(w) => End::Word(w.into()),
            co::Trail::Days(_) | co::Trail::None => End::None,
        };
        rows.push(Row { end, ..row(format!("change:{}", c.id), "dumbbell", co::row_title(c), co::row_line(c)) });
    }
    rows
}

/// The count on Train's bell: what needs him, never what the app did by itself.
pub fn waiting(d: Option<&CoachData>) -> usize {
    usize::from(d.is_some_and(|d| d.advice.is_some()))
}

/// Changes made since the feed was last opened.
fn unseen(d: &CoachData, seen: Option<i64>) -> usize {
    changes(d).into_iter().filter(|c| c.status == "applied" && seen.is_none_or(|s| c.applied_at.is_some_and(|a| a > s))).count()
}

/// Train's line under the key: whether anything needs him, and what the app did since he looked.
pub fn status(d: Option<&CoachData>, seen: Option<i64>) -> String {
    let Some(d) = d else { return String::new() };
    match (waiting(Some(d)), unseen(d, seen)) {
        (0, 0) => "Nothing needs you".into(),
        (0, 1) => "1 change made for you · nothing needs you".into(),
        (0, n) => format!("{n} changes made for you · nothing needs you"),
        (1, _) => "1 thing needs you".into(),
        (n, _) => format!("{n} things need you"),
    }
}

/// The page's mono line under its title.
pub fn meta(rows: &[Row]) -> String {
    match rows.iter().filter(|r| r.hot).count() {
        0 => "Nothing needs you".into(),
        1 => "1 needs you".into(),
        n => format!("{n} need you"),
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
pub fn page(cx: &mut Ctx, rows: &[Row], out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    y += open::BAR_H + 26.0;
    let ts = open::ty::title().size_to(42.0);
    cx.c.text("Notifications", X, y, ts);
    y += ts.lh() + 8.0;
    cx.c.text_fit(&upper(&meta(rows)), X, y, W, ty::lab_s());
    y += ty::lab_s().lh() + 32.0;
    if rows.is_empty() {
        // An inbox has no shape to draw at zero: one plain line says what fills it.
        return y + cx.c.para(EMPTY, X, y, W, ty::b_m().color(t::MUTED), 4) + 40.0;
    }
    let mut col = Col { x: X, w: W, y };
    for (ri, r) in rows.iter().enumerate() {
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
        End::Word(w) => cx.c.measure(&upper(w), word) + 12.0,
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
        End::Word(w) => {
            let s = word.right().color(t::CAP);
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

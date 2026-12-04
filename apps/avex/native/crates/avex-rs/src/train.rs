//! The Train page (RS_SPEC.md 3.1, layout A): today's answer, the one key, this week, what the
//! coach changed, two readings and Recent. Everything it says comes from [`today::Train`], worked
//! out by the store's worker; every piece is placed by the column ([`Col`]) under the one before
//! it, with the gaps named here.

use crate::draw::Canvas;
use crate::kit::{self, Col, Ctx};
use crate::theme::{self as t, ty, upper};
use crate::today::{self, Mark};

/// The page's top: the first line box starts here (Relay design 48 pads the page 58 and 24).
pub const TOP: f32 = 58.0;

/// The gaps down the page, in units, as Relay design 48 lays the page out.
mod gap {
    /// Between the page's sections (the answer, the week, the coach, the readings, Recent).
    pub const SECTION: f32 = 30.0;
    /// Between today's answer and its key.
    pub const ANSWER_KEYS: f32 = 22.0;
    /// Between the lines of today's answer.
    pub const ANSWER: f32 = 8.0;
    /// This week: heading, letters, marks.
    pub const WEEK: f32 = 12.0;
    pub const LETTER_MARK: f32 = 8.0;
    /// The coach: heading and its line.
    pub const COACH: f32 = 16.0;
    /// A reading's lines.
    pub const READING: f32 = 5.0;
    /// Recent: the heading and the first row, and between rows.
    pub const RECENT: f32 = 18.0;
    /// A recent row's name and its note.
    pub const RECENT_LINES: f32 = 2.0;
}

/// A day's column and its mark's box.
const DAY_W: f32 = 40.0;
const MARK_BOX: f32 = 32.0;
const SPARK_W: f32 = 126.0;
const SPARK_H: f32 = 20.0;
const SPARK_STROKE: f32 = 1.75;
/// The space between the two readings.
const READING_GUTTER: f32 = 20.0;
/// A recent row's date column.
const DATE_W: f32 = 48.0;

/// What a tap on the page asked for.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Act {
    /// The one key, with what it does.
    Key(today::Key),
    /// "Different day" under Start: the sheet of the plan's other days.
    DifferentDay,
    /// A Recent row: that workout's page.
    Open(i64),
    /// "ALL HISTORY →" under Recent.
    History,
    /// The coach section: its header or a row (the Coach page), Undo, the gear advice.
    Coach(crate::coach::TrainAct),
    /// The check-in's row.
    Checkin,
    /// "Log cardio" under a rest day's key: the log sheet.
    LogCardio,
    /// A cardio row of Recent: its sheet.
    OpenCardio(i64),
}

/// "Different day"'s tap box under the key (the words centred in it).
const OTHER_H: f32 = 42.0;

/// Draw the page; returns the content's height and what was tapped.
pub fn page(cx: &mut Ctx, d: &today::Train, notice: Option<&str>, offer_checkin: bool) -> (f32, Option<Act>) {
    let mut act = None;
    let mut col = Col::page(TOP);

    // Today's answer.
    col.text(cx.c, &upper(&d.date), ty::lab_m());
    col.gap(gap::ANSWER);
    col.text(cx.c, &d.title, ty::display());
    col.gap(gap::ANSWER);
    col.para(cx.c, &d.reason, ty::b_l().size_to(15.0).color(t::MUTED), 3);
    if !d.plan.is_empty() {
        col.gap(gap::ANSWER);
        col.text(cx.c, &d.plan, ty::b_s().size_to(13.0).color(t::CAP));
    }

    // The one key.
    col.gap(gap::ANSWER_KEYS);
    let (kh, tapped) = match d.key {
        today::Key::Anyway(_) => kit::outlined(cx, col.x, col.y, col.w, d.key_words),
        _ => kit::light(cx, col.x, col.y, col.w, d.key_words),
    };
    col.take(kh);
    if tapped {
        act = Some(Act::Key(d.key.clone()));
    }
    // "Different day" (RS_SPEC 3.1): another day of the plan, today only.
    if !d.days.is_empty() && matches!(d.key, today::Key::Start(_)) {
        let y = col.take(OTHER_H);
        let ws = ty::t_m().color(t::MUTED).center();
        cx.c.text("Different day", col.x + col.w / 2.0, y + (OTHER_H - ws.lh()) / 2.0, ws);
        cx.mark("different-day", col.x, y, col.w, OTHER_H);
        if cx.tap(col.x, y, col.w, OTHER_H) {
            act = Some(Act::DifferentDay);
        }
    }
    // A rest day offers cardio under its key (RS_SPEC 3.1).
    if matches!(d.key, today::Key::Anyway(_)) && d.cardio.is_some() {
        let y = col.take(OTHER_H);
        let ws = ty::t_m().color(t::MUTED).center();
        cx.c.text("Log cardio", col.x + col.w / 2.0, y + (OTHER_H - ws.lh()) / 2.0, ws);
        cx.mark("train-log-cardio", col.x, y, col.w, OTHER_H);
        if cx.tap(col.x, y, col.w, OTHER_H) {
            act = Some(Act::LogCardio);
        }
    }
    if let Some(n) = notice {
        col.gap(gap::ANSWER);
        col.para(cx.c, n, ty::b_s().color(t::ACCENT), 3);
    }

    // The check-in, once a day: a quiet row above the week, never a banner.
    if offer_checkin {
        col.gap(gap::ANSWER);
        if crate::coach::checkin_row(cx, &mut col) {
            act = Some(Act::Checkin);
        }
        col.gap(gap::SECTION - 14.0);
    } else {
        col.gap(gap::SECTION);
    }
    // This week.
    col.pair(
        cx.c,
        &upper("This week"),
        ty::lab_l(),
        &upper(&d.week_count),
        ty::lab_m(),
    );
    col.gap(gap::WEEK);
    let letter = ty::lab_m();
    let ly = col.take(letter.lh());
    col.gap(gap::LETTER_MARK);
    let my = col.take(MARK_BOX);
    // Seven columns DAY_W wide, spread edge to edge.
    let step = (col.w - DAY_W) / 6.0;
    for (i, (l, mark)) in d.week.iter().enumerate() {
        let x = col.x + DAY_W / 2.0 + i as f32 * step;
        cx.c.text(
            l,
            x,
            ly,
            letter
                .color(if i == d.today { t::INK } else { t::CAP })
                .center(),
        );
        day_mark(cx.c, x, my + MARK_BOX / 2.0, *mark);
    }

    // What the coach changed this week, the gear advice, the block.
    col.gap(gap::SECTION);
    match &d.coach {
        Some(c) => {
            if let Some(a) = crate::coach::section(cx, &mut col, c) {
                act = Some(Act::Coach(a));
            }
        }
        None => {
            col.pair(cx.c, &upper("Coach · this week"), ty::lab_l(), &upper("Not run"), ty::lab_m());
            col.gap(gap::COACH);
            col.para(cx.c, today::COACH_ZERO, ty::b_m().size_to(13.0).color(t::MUTED), 2);
        }
    }

    // Two readings.
    col.gap(gap::SECTION);
    let mut halves = col.split(2, READING_GUTTER);
    for (r, h) in d.readings.iter().zip(halves.iter_mut()) {
        reading(cx.c, h, r);
    }
    col.below(&halves);

    // Recent: the last three workouts, each opening its page, then the way into History.
    col.gap(gap::SECTION);
    col.text(cx.c, &upper("Recent"), ty::lab_l());
    if d.recent.is_empty() {
        col.gap(gap::RECENT);
        col.para(
            cx.c,
            "Your finished workouts land here.",
            ty::b_m().size_to(13.0).color(t::MUTED),
            2,
        );
    }
    for r in &d.recent {
        col.gap(gap::RECENT);
        let y0 = col.y;
        recent(cx.c, &mut col, r);
        let h = col.y - y0;
        let name = if r.cardio { format!("recent-cardio:{}", r.session) } else { format!("recent:{}", r.session) };
        cx.mark(name, col.x, y0 - 8.0, col.w, h + 16.0);
        if cx.tap(col.x - t::PAD, y0 - 8.0, col.w + 2.0 * t::PAD, h + 16.0) {
            act = Some(if r.cardio { Act::OpenCardio(r.session) } else { Act::Open(r.session) });
        }
    }
    if !d.recent.is_empty() {
        col.gap(14.0);
        let ls = ty::lab_l().color(t::ACCENT);
        // Geist Mono has no →: the arrow is the drawn glyph.
        let words = "ALL HISTORY";
        let ww = cx.c.measure(words, ls) + 8.0 + 14.0;
        let y = col.take(ls.lh());
        cx.c.text(words, col.x, y, ls);
        cx.c.icon("arrow-right", col.x + ww - 7.0, y + ls.lh() / 2.0, 14.0, t::ACCENT);
        cx.mark("all-history", col.x - 8.0, y - 14.0, ww + 16.0, ls.lh() + 28.0);
        if cx.tap(col.x - 8.0, y - 14.0, ww + 16.0, ls.lh() + 28.0) {
            act = Some(Act::History);
        }
    }
    (col.y + 24.0, act)
}

fn day_mark(c: &mut Canvas, x: f32, y: f32, mark: Mark) {
    match mark {
        Mark::Trained => c.circle(x, y, 6.0, t::ACCENT),
        Mark::Today => c.outline(x - 8.0, y - 8.0, 16.0, 16.0, 8.0, 2.0, t::ACCENT),
        Mark::Planned => c.outline(x - 6.0, y - 6.0, 12.0, 12.0, 6.0, 1.5, t::CAP),
        Mark::Missed => c.outline(x - 6.0, y - 6.0, 12.0, 12.0, 6.0, 1.5, t::DIM),
        Mark::Rest => c.icon("moon", x, y, 16.0, t::CAP),
        Mark::RestToday => c.icon("moon", x, y, 16.0, t::INK),
        Mark::Cardio => c.icon_stroked("pulse", x, y, 18.0, t::ACCENT, 2.0),
        Mark::CardioPlanned => c.icon("pulse", x, y, 18.0, t::CAP),
        Mark::CardioToday => c.icon_stroked("pulse", x, y, 18.0, t::INK, 2.0),
    }
}

/// A reading: its label, the figure with its unit, a line under it and its trend. With nothing
/// to show, the figure's line says so in the figure's place, and no trend is drawn.
fn reading(c: &mut Canvas, col: &mut Col, r: &today::Reading) {
    col.text(c, &upper(r.label), ty::lab_m());
    col.gap(gap::READING);
    let vs = ty::figure();
    let top = col.take(vs.lh());
    match &r.value {
        Some(v) => {
            let vw = c.text(v, col.x, top, vs);
            // The unit sits on the figure's baseline.
            let us = ty::b_m().size_to(13.0).color(t::MUTED);
            let gap_w = c.measure(" ", vs);
            let drop = c.baseline(vs) - c.baseline(us);
            c.text(r.unit, col.x + vw + gap_w, top + drop, us);
        }
        None => {
            c.text_fit("None yet", col.x, top, col.w, vs.color(t::DIM));
        }
    }
    col.gap(gap::READING);
    col.text(c, &r.note, ty::b_s().color(t::MUTED));
    col.gap(gap::READING);
    let sy = col.take(SPARK_H);
    if r.trend.len() < 2 {
        return;
    }
    let (lo, hi) = r
        .trend
        .iter()
        .fold((f32::MAX, f32::MIN), |(a, b), x| (a.min(*x), b.max(*x)));
    // A trend that moved less than `span` draws shorter, centred.
    let h = SPARK_H * ((hi - lo) / r.span.max(1e-6)).min(1.0);
    let pts = smooth(&r.trend);
    c.stroke_path(
        r.label,
        &pts,
        col.x,
        sy + (SPARK_H - h) / 2.0,
        SPARK_W.min(col.w),
        h,
        SPARK_STROKE,
        t::ACCENT,
    );
}

/// One recent workout: the date at the left (weekday over the day), its name (and PR), its note.
fn recent(c: &mut Canvas, col: &mut Col, r: &today::Recent) {
    let (wk, day) = (ty::lab_s(), ty::figure());
    let (name, note) = (ty::t_m(), ty::b_m().size_to(13.0).color(t::MUTED));
    let h = (wk.lh() + day.lh()).max(name.lh() + gap::RECENT_LINES + note.lh());
    let top = col.take(h);
    c.text(&r.weekday, col.x, top, wk);
    c.text(&r.day, col.x, top + wk.lh(), day);
    let x = col.x + DATE_W;
    let w = col.w - DATE_W;
    let nw = c.text_fit(&r.name, x, top, w - 50.0, name);
    if r.pr {
        // The record badge: accent, mono capitals, as the drawing's.
        let bs = ty::lab_s()
            .color(t::ON_ACCENT)
            .face(crate::draw::Weight::MonoMedium)
            .center();
        let bw = c.measure("PR", bs) + 16.0;
        let bh = bs.lh() + 4.0;
        let bx = x + nw + 10.0;
        let by = top + (name.lh() - bh) / 2.0;
        c.rect(bx, by, bw, bh, 4.0, t::ACCENT);
        c.text("PR", bx + bw / 2.0, by + 2.0, bs);
    }
    c.text_fit(&r.note, x, top + name.lh() + gap::RECENT_LINES, w - if r.cardio { 40.0 } else { 0.0 }, note);
    if r.cardio {
        // The drawing's cardio row: the pulse where a workout's bars would be.
        c.icon("pulse", col.x + col.w - 18.0, top + h / 2.0, 24.0, t::MUTED);
    }
}

/// Readings as a smooth line (Catmull-Rom, sampled), each 0..1 across and down the box
/// (the highest reading at the top).
fn smooth(v: &[f32]) -> Vec<(f32, f32)> {
    let (lo, hi) = v
        .iter()
        .fold((f32::MAX, f32::MIN), |(a, b), x| (a.min(*x), b.max(*x)));
    let span = (hi - lo).max(1e-6);
    let p: Vec<(f32, f32)> = v
        .iter()
        .enumerate()
        .map(|(i, x)| {
            (
                i as f32 / (v.len() - 1).max(1) as f32,
                1.0 - (x - lo) / span,
            )
        })
        .collect();
    let at = |i: isize| p[i.clamp(0, p.len() as isize - 1) as usize];
    let mut out = Vec::new();
    for i in 0..p.len() as isize - 1 {
        let (p0, p1, p2, p3) = (at(i - 1), at(i), at(i + 1), at(i + 2));
        for s in 0..8 {
            let t = s as f32 / 8.0;
            let f = |a: f32, b: f32, c: f32, d: f32| {
                0.5 * (2.0 * b
                    + (c - a) * t
                    + (2.0 * a - 5.0 * b + 4.0 * c - d) * t * t
                    + (3.0 * b - a - 3.0 * c + d) * t * t * t)
            };
            out.push((
                f(p0.0, p1.0, p2.0, p3.0),
                f(p0.1, p1.1, p2.1, p3.1).clamp(0.0, 1.0),
            ));
        }
    }
    out.push(*p.last().unwrap_or(&(1.0, 0.5)));
    out
}

#[cfg(test)]
mod tests {
    #[test]
    fn the_sparkline_starts_and_ends_on_its_readings() {
        let s = super::smooth(&[1.0, 2.0, 3.0, 2.0, 1.0, 0.0, 1.0]);
        assert_eq!(s[0], (0.0, 1.0 - 1.0 / 3.0));
        assert_eq!(*s.last().unwrap(), (1.0, 1.0 - 1.0 / 3.0));
        assert!(
            s.iter()
                .all(|(x, y)| (0.0..=1.0).contains(x) && (0.0..=1.0).contains(y))
        );
    }
}

/// What the "Different day" sheet asked for.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Pick {
    Day(String),
    Close,
}

/// The "Different day" sheet: the plan's other days, each with its lift and set counts. A pick
/// is today's answer for today only.
pub fn day_sheet(cx: &mut Ctx, d: &today::Train, bottom: f32) -> Option<Pick> {
    let x = 16.0;
    let w = crate::draw::WIDTH - 32.0;
    let hs = ty::lab_l().color(t::MUTED);
    let cap = ty::b_s().size_to(13.0).color(t::MUTED);
    let caption = "Train another day of the plan today. Tomorrow follows the plan again.";
    let name_s = ty::t_s().semi();
    let line_s = ty::b_s().size_to(13.0).color(t::MUTED);
    let row_h = 14.0 + name_s.lh() + 2.0 + line_s.lh() + 14.0;
    let n = d.days.len() as f32;
    let cap_h = cx.c.para_h(caption, w - 16.0, cap, 3);
    let h = 22.0 + hs.lh() + 10.0 + cap_h + 16.0 + n * row_h + (n - 1.0).max(0.0) * 2.0 + 24.0;
    let top = crate::workout::sheet_frame(cx, h, bottom, 1.0);
    let mut y = top + 22.0;
    cx.c.text(&upper("Different day"), x + 8.0, y, hs);
    y += hs.lh() + 10.0;
    y += cx.c.para(caption, x + 8.0, y, w - 16.0, cap, 3) + 16.0;
    let mut out = None;
    for (i, p) in d.days.iter().enumerate() {
        if i > 0 {
            y += 2.0;
        }
        crate::workout::member(cx, x, y, w, row_h, i == 0, i + 1 == d.days.len());
        cx.c.text(&p.name, x + 18.0, y + 14.0, name_s);
        cx.c.text(&p.line, x + 18.0, y + 14.0 + name_s.lh() + 2.0, line_s);
        cx.mark(format!("day:{}", p.key), x, y, w, row_h);
        if cx.tap(x, y, w, row_h) {
            out = Some(Pick::Day(p.key.clone()));
        }
        y += row_h;
    }
    if out.is_none() && crate::workout::outside(cx, [0.0, top, crate::draw::WIDTH, 3000.0]) {
        out = Some(Pick::Close);
    }
    out
}

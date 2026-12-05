//! The Train page (RS_SPEC.md 3.1, layout A as Relay design 52 has it): today's answer, the one
//! key in the accent, this week, two readings and Recent, with the bell at the top right. What the
//! coach changed is not here: it is the notifications feed's (`notify.rs`), and the bell counts
//! what is waiting there. Everything the page says comes from [`today::Train`], worked out by the
//! store's worker; every piece is placed by the column ([`Col`]) under the one before it, with the
//! gaps named here.

use crate::draw::{Canvas, WIDTH};
use crate::kit::{self, Col, Ctx};
use crate::theme::{self as t, ty, upper};
use crate::today::{self, Mark};

/// The page's top: the first line box starts here (Relay design 48 pads the page 58 and 24).
pub const TOP: f32 = 58.0;

/// The gaps down the page, in units, as Relay design 48 lays the page out.
pub mod gap {
    /// Between the page's sections (the answer, the week, the readings, Recent).
    pub const SECTION: f32 = 30.0;
    /// Between today's answer and its key.
    pub const ANSWER_KEYS: f32 = 22.0;
    /// Between the lines of today's answer.
    pub const ANSWER: f32 = 8.0;
    /// This week: heading, letters, marks.
    pub const WEEK: f32 = 12.0;
    pub const LETTER_MARK: f32 = 8.0;
    /// A reading's lines.
    pub const READING: f32 = 5.0;
    /// Recent: the heading and the first row, and between rows.
    pub const RECENT: f32 = 18.0;
    /// A recent row's name and its note.
    pub const RECENT_LINES: f32 = 2.0;
}

/// A day's column and its mark's box.
pub const DAY_W: f32 = 40.0;
pub const MARK_BOX: f32 = 32.0;
const SPARK_W: f32 = 126.0;
const SPARK_H: f32 = 20.0;
const SPARK_STROKE: f32 = 1.75;
/// The last workouts' bars: each one's width, the space between two, their corners.
const BAR_W: f32 = 12.0;
const BAR_GAP: f32 = 3.0;
const BAR_R: f32 = 1.5;
/// The bell: its drawn size and its centre from the page's right edge.
const BELL: f32 = 22.0;
const BELL_IN: f32 = 35.0;
/// The space between the two readings.
const READING_GUTTER: f32 = 20.0;
/// A recent row's figure, and the space between it and the words.
const BADGE: f32 = 44.0;
const BADGE_GAP: f32 = 14.0;

/// What a tap on the page asked for.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Act {
    /// The one key, with what it does.
    Key(today::Key),
    /// A Recent row: that workout's page.
    Open(i64),
    /// "ALL HISTORY →" under Recent.
    History,
    /// The bell: the notifications feed.
    Feed,
    /// "Log cardio" under a rest day's key: the log sheet.
    LogCardio,
    /// A cardio row of Recent: its sheet.
    OpenCardio(i64),
    /// One of the two readings (0 the left): the list of what it can show.
    Reading(usize),
    /// The title: the day page, on this plan day.
    Plan(String),
}

/// "Log cardio"'s tap box under a rest day's key (the words centred in it).
const OTHER_H: f32 = 42.0;

/// Draw the page; returns the content's height and what was tapped. `waiting` is the count on the
/// bell (`notify::waiting`).
pub fn page(cx: &mut Ctx, d: &today::Train, notice: Option<&str>, waiting: usize) -> (f32, Option<Act>) {
    let mut act = None;
    let mut col = Col::page(TOP);

    // The bell, level with the date's line.
    if bell(cx, WIDTH - BELL_IN, TOP + ty::lab_m().lh() / 2.0, waiting) {
        act = Some(Act::Feed);
    }

    // Today's answer.
    col.text(cx.c, &upper(&d.date), ty::lab_m());
    col.gap(gap::ANSWER);
    // The title wraps to two lines rather than ending in "…"; past two, it steps down a size.
    let big = ty::display();
    let fits = cx.c.wrap(&d.title, col.w - 26.0, big, usize::MAX).len() <= 2;
    let title_y = col.y;
    let mut title = Col { x: col.x, w: col.w - 26.0, y: col.y };
    title.para(cx.c, &d.title, if fits { big } else { big.size_to(36.0) }, 2);
    col.below(std::slice::from_ref(&title));
    // The title is the way into the day's plan (its lifts, the days after it): a quiet chevron
    // at its right says so.
    if !d.plan_day.is_empty() {
        cx.c.icon("chevron-right", col.x + col.w - 8.0, title_y + (col.y - title_y) / 2.0, 18.0, t::CAP);
        cx.mark("train-title", col.x - 8.0, title_y - 4.0, col.w + 16.0, col.y - title_y + 8.0);
        if cx.tap(col.x - 8.0, title_y - 4.0, col.w + 16.0, col.y - title_y + 8.0) {
            act = Some(Act::Plan(d.plan_day.clone()));
        }
    }
    // One line under the title on an ordinary day: the plan's facts. The reason is said only when
    // it changes the day (`Train::why`); the owner found the three lines there "too much writing".
    if !d.why.is_empty() {
        col.gap(gap::ANSWER);
        col.para(cx.c, &d.why, ty::b_l().size_to(15.0).color(t::MUTED), 2);
    }
    if !d.plan.is_empty() {
        col.gap(gap::ANSWER);
        col.text(cx.c, &d.plan, ty::b_m().color(t::MUTED));
    }

    // The one key.
    col.gap(gap::ANSWER_KEYS);
    let (kh, tapped) = match d.key {
        today::Key::Anyway(_) => kit::outlined(cx, col.x, col.y, col.w, d.key_words),
        _ => kit::light(cx, col.x, col.y, col.w, d.key_words),
    };
    cx.mark("train-key", col.x, col.y, col.w, kh);
    col.take(kh);
    if tapped {
        act = Some(Act::Key(d.key.clone()));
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
        col.para(cx.c, n, ty::b_s().color(t::accent()), 3);
    }

    // This week.
    col.gap(gap::SECTION);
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
    if let Some(n) = d.week_note {
        col.gap(gap::ANSWER);
        col.para(cx.c, n, ty::b_s().size_to(13.0).color(t::MUTED), 2);
    }

    // Two readings.
    col.gap(gap::SECTION);
    let mut halves = col.split(2, READING_GUTTER);
    for (i, (r, h)) in d.readings.iter().zip(halves.iter_mut()).enumerate() {
        let (x0, y0) = (h.x, h.y);
        reading(cx.c, h, r);
        // Each is a key: the mark beside its label says so, and a tap lists what it can show.
        let ls = ty::lab_m();
        let lw = cx.c.measure(&upper(r.label), ls);
        cx.c.icon("chevron-down", x0 + lw + 10.0, y0 + ls.lh() / 2.0, 12.0, t::CAP);
        let hit = [x0 - 8.0, y0 - 10.0, h.w + 12.0, h.y - y0 + 14.0];
        if cx.pressed(hit[0], hit[1], hit[2], hit[3]) {
            cx.c.rect(hit[0], hit[1], hit[2], hit[3], t::KEY_R, t::WASH);
        }
        cx.mark(format!("reading:{i}"), hit[0], hit[1], hit[2], hit[3]);
        if cx.tap(hit[0], hit[1], hit[2], hit[3]) {
            act = Some(Act::Reading(i));
        }
    }
    col.below(&halves);

    // Recent: the last three workouts, each opening its page, then the way into History.
    col.gap(gap::SECTION);
    let hy = col.text(cx.c, &upper("Recent"), ty::lab_l());
    if !d.recent.is_empty() {
        // "ALL HISTORY →" at the heading's right. Geist Mono has no →: the arrow is the drawn glyph.
        let ls = ty::lab_m().color(t::accent());
        let words = "ALL HISTORY";
        let ww = cx.c.measure(words, ls) + 6.0 + 13.0;
        let (lx, ly) = (col.x + col.w - ww, hy + (ty::lab_l().lh() - ls.lh()) / 2.0);
        cx.c.text(words, lx, ly, ls);
        cx.c.icon("arrow-right", col.x + col.w - 6.5, ly + ls.lh() / 2.0, 13.0, t::accent());
        cx.mark("all-history", lx - 12.0, hy - 15.0, ww + 12.0 + t::PAD, ty::lab_l().lh() + 30.0);
        if cx.tap(lx - 12.0, hy - 15.0, ww + 12.0 + t::PAD, ty::lab_l().lh() + 30.0) {
            act = Some(Act::History);
        }
    }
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
        recent(cx, &mut col, r);
        let h = col.y - y0;
        let name = if r.cardio { format!("recent-cardio:{}", r.session) } else { format!("recent:{}", r.session) };
        kit::row_wash(cx, col.x, y0 - 8.0, col.w, h + 16.0);
        cx.mark(name, col.x, y0 - 8.0, col.w, h + 16.0);
        if cx.tap(col.x - t::PAD, y0 - 8.0, col.w + 2.0 * t::PAD, h + 16.0) {
            act = Some(if r.cardio { Act::OpenCardio(r.session) } else { Act::Open(r.session) });
        }
    }
    (col.y + 24.0, act)
}

/// A row of the readings' list.
const SHOWN_ROW: f32 = 54.0;

/// The list of what a reading can show, as a sheet over Train: each with what it measures, the
/// one shown there ticked, the one on the other side named so (picking it swaps the two). Returns
/// the one picked, and whether the sheet was dismissed.
pub fn shown_sheet(cx: &mut Ctx, shown: [today::Shown; 2], slot: usize, bottom: f32) -> (Option<today::Shown>, bool) {
    let (x, w) = (t::PAD - 8.0, WIDTH - 2.0 * (t::PAD - 8.0));
    let hs = ty::lab_l();
    let h = 22.0 + hs.lh() + 12.0 + SHOWN_ROW * today::Shown::ALL.len() as f32 + 20.0;
    let top = crate::workout::sheet_frame(cx, h, bottom, 1.0);
    let mut y = top + 22.0;
    cx.c.text(&upper("Show here"), x + 8.0, y, hs);
    y += hs.lh() + 12.0;
    let (ns, vs) = (ty::t_m().size_to(16.0), ty::lab_s());
    let mut picked = None;
    let slot = slot.min(1);
    for k in today::Shown::ALL {
        if cx.pressed(x, y, w, SHOWN_ROW) {
            cx.c.rect(x, y, w, SHOWN_ROW, t::KEY_R, t::WASH);
        }
        let ty0 = y + (SHOWN_ROW - ns.lh() - 3.0 - vs.lh()) / 2.0;
        cx.c.text_fit(k.name(), x + 8.0, ty0, w - 110.0, ns);
        cx.c.text_fit(&upper(k.what()), x + 8.0, ty0 + ns.lh() + 3.0, w - 60.0, vs);
        if shown[slot] == k {
            cx.c.icon("check", x + w - 18.0, y + SHOWN_ROW / 2.0, 18.0, t::INK);
        } else if shown[1 - slot] == k {
            cx.c.text(&upper("Beside it"), x + w - 8.0, ty0 + (ns.lh() - vs.lh()) / 2.0, vs.right());
        }
        cx.mark(format!("show:{}", k.code()), x, y, w, SHOWN_ROW);
        if cx.tap(x, y, w, SHOWN_ROW) {
            picked = Some(k);
        }
        y += SHOWN_ROW;
    }
    (picked, crate::workout::sheet_out(cx, top))
}

pub fn day_mark(c: &mut Canvas, x: f32, y: f32, mark: Mark) {
    match mark {
        Mark::Trained => c.circle(x, y, 6.0, t::accent()),
        Mark::Today => c.outline(x - 8.0, y - 8.0, 16.0, 16.0, 8.0, 2.0, t::accent()),
        Mark::Planned => c.outline(x - 6.0, y - 6.0, 12.0, 12.0, 6.0, 1.5, t::CAP),
        Mark::Missed => c.outline(x - 6.0, y - 6.0, 12.0, 12.0, 6.0, 1.5, t::DIM),
        Mark::Unset => c.circle(x, y, 2.5, t::DIM),
        Mark::Rest => c.icon("moon", x, y, 16.0, t::CAP),
        Mark::Holiday => c.icon("sun", x, y, 16.0, t::CAP),
        Mark::RestToday => c.icon("moon", x, y, 16.0, t::INK),
        Mark::Cardio => c.icon_stroked("pulse", x, y, 18.0, t::accent(), 2.0),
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
            let uw = c.text(r.unit, col.x + vw + gap_w, top + drop, us);
            if r.pr {
                kit::tag(c, col.x + vw + gap_w + uw + 8.0, top + (vs.lh() - kit::tag_h()) / 2.0, "PR");
            }
        }
        None => {
            c.text_fit("None yet", col.x, top, col.w, vs.color(t::CAP));
        }
    }
    col.gap(gap::READING);
    col.text(c, &r.note, ty::b_s().color(t::MUTED));
    col.gap(gap::READING);
    let sy = col.take(SPARK_H);
    if r.trend.len() < 2 {
        return;
    }
    if r.bars {
        bars(c, col.x, sy, &r.trend);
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
        t::accent(),
    );
}

/// The last workouts' volumes as bars standing on one line, each from zero against the tallest,
/// the newest in the accent and the others dim.
fn bars(c: &mut Canvas, x: f32, y: f32, v: &[f32]) {
    let hi = v.iter().fold(0.0f32, |a, b| a.max(*b)).max(1e-6);
    let last = v.len() - 1;
    for (i, val) in v.iter().enumerate() {
        let h = (SPARK_H * (val / hi).clamp(0.0, 1.0)).max(2.0);
        c.rect(x + i as f32 * (BAR_W + BAR_GAP), y + SPARK_H - h, BAR_W, h, BAR_R, if i == last { t::accent() } else { t::DIM });
    }
}

/// The bell with what is waiting in the feed on it: a count on the accent, never a bare dot, and
/// nothing at zero. 48 units to the finger. True when tapped.
fn bell(cx: &mut Ctx, x: f32, y: f32, waiting: usize) -> bool {
    cx.c.icon("bell", x, y, BELL, t::MUTED);
    if waiting > 0 {
        // Past nine the exact number changes nothing.
        let words = if waiting > 9 { "9+".to_string() } else { waiting.to_string() };
        let s = ty::lab_s().color(t::on_accent()).face(crate::draw::Weight::MonoMedium).center();
        let h = s.lh() + 2.0;
        let w = (cx.c.measure(&words, s) + 8.0).max(h);
        let (bx, by) = (x + 3.0, y - BELL / 2.0 - 4.0);
        // A ground ring keeps the count off the bell's line.
        cx.c.rect(bx - 2.0, by - 2.0, w + 4.0, h + 4.0, (h + 4.0) / 2.0, t::ground());
        cx.c.rect(bx, by, w, h, h / 2.0, t::accent());
        cx.c.text(&words, bx + w / 2.0, by + 1.0, s);
    }
    cx.mark("bell", x - 24.0, y - 24.0, 48.0, 48.0);
    cx.tap(x - 24.0, y - 24.0, 48.0, 48.0)
}

/// One recent workout: its figure (the half of the body it trained most, lit by its sets; the
/// pulse on a cardio row), then its name (and PR) over the day and its note.
fn recent(cx: &mut Ctx, col: &mut Col, r: &today::Recent) {
    let (name, note) = (ty::t_m(), ty::b_m().size_to(13.0).color(t::MUTED));
    let th = name.lh() + gap::RECENT_LINES + note.lh();
    let h = th.max(BADGE);
    let top = col.take(h);
    let by = top + (h - BADGE) / 2.0;
    if r.cardio {
        cx.c.rect(col.x, by, BADGE, BADGE, t::KEY_R, t::tile());
        cx.c.icon("pulse", col.x + BADGE / 2.0, by + BADGE / 2.0, 22.0, t::MUTED);
    } else {
        crate::body::badge(cx, col.x, by, BADGE, &r.muscles);
    }
    let x = col.x + BADGE + BADGE_GAP;
    let w = col.w - BADGE - BADGE_GAP;
    let ty0 = top + (h - th) / 2.0;
    let tag_w = if r.pr { kit::tag_w(cx.c, "PR") + 10.0 } else { 0.0 };
    let nw = cx.c.text_fit(&r.name, x, ty0, w - tag_w, name);
    if r.pr {
        kit::tag(cx.c, x + nw + 10.0, ty0 + (name.lh() - kit::tag_h()) / 2.0, "PR");
    }
    cx.c.text_fit(&format!("{} · {}", r.when, r.note), x, ty0 + name.lh() + gap::RECENT_LINES, w, note);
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

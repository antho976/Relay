//! The first run (RS_SPEC.md 6; Relay design 48, `profile--setup.png`), shown instead of the tabs
//! while the store has no program. Its first question is the drawing's: bring in the Kotlin app's
//! backup, or start empty. Bringing it in opens the system's file picker (Android; the desktop has
//! `--import`), runs the import with its steps drawn, and ends on what the store's report says.
//! Starting empty asks the week (which weekdays, so how many days) and shows the gear the plan is
//! built for; its one key builds the plan. An import replaces everything, so it is offered here
//! only; a later way in belongs to Settings. The drawing's meter has three steps; this run has two
//! (the history, then the week with the gear), so it says "1 of 2".

use crate::kit::{self, Col, Ctx};
use crate::theme::{self as t, ty, upper};
use crate::today::{self, LETTERS};

mod gap {
    pub const TITLE: f32 = 22.0;
    pub const LINES: f32 = 10.0;
    pub const SECTION: f32 = 32.0;
    pub const DAYS: f32 = 20.0;
    pub const GEAR: f32 = 14.0;
    pub const GEAR_LINES: f32 = 2.0;
}

/// A weekday's round key.
const DAY_D: f32 = 40.0;

/// The page's answers so far.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Form {
    /// Monday first.
    pub days: [bool; 7],
    /// The plan is being built: the key waits.
    pub building: bool,
    /// The history question is answered (start empty): the week and the gear show.
    pub week: bool,
    /// "Bring it all in" is the card chosen (the drawing's default); else "Start empty".
    pub bring: bool,
    /// The file picker is open, or the import is running: the key waits.
    pub importing: bool,
    /// Where the import has got to, drawn under the key.
    pub step: Option<crate::backup::Step>,
}

impl Default for Form {
    /// Four days, Monday, Tuesday, Thursday, Friday: the Kotlin app's default for four.
    fn default() -> Form {
        Form {
            days: [true, true, false, true, true, false, false],
            building: false,
            week: false,
            bring: true,
            importing: false,
            step: None,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Act {
    /// Turn this weekday on or off.
    Day(usize),
    Build,
    /// Choose "Bring it all in" (true) or "Start empty".
    Bring(bool),
    /// Continue past the history question.
    Continue,
}

/// The step meter and its line: "1 of 2 · then your week and gear".
fn meter(cx: &mut Ctx, col: &mut Col, step: usize, words: &str) {
    let cells = [
        if step >= 1 { t::accent() } else { t::track() },
        if step >= 2 { t::accent() } else { t::track() },
    ];
    let y = col.take(4.0);
    kit::meter(cx.c, col.x, y, col.w, 4.0, 4.0, &cells);
    col.gap(gap::LINES);
    col.text(cx.c, &upper(&format!("{step} of 2 · {words}")), ty::lab_s());
    col.gap(gap::TITLE);
}

/// One of the two answer cards, tapped as a whole; the chosen one in the accent.
fn card(cx: &mut Ctx, col: &mut Col, name: &str, title: &str, line: &str, on: bool) -> bool {
    let pad = 16.0;
    let h = pad * 2.0 + ty::t_m().lh() + 6.0 + ty::b_m().lh();
    let y = col.take(h);
    if on {
        cx.c.rect(col.x, y, col.w, h, 12.0, t::accent_wash());
        cx.c.outline(col.x, y, col.w, h, 12.0, 1.5, t::accent());
    } else {
        cx.c.outline(col.x, y, col.w, h, 12.0, 1.0, t::outline());
    }
    cx.c.text(title, col.x + pad, y + pad, ty::t_m());
    cx.c.text(line, col.x + pad, y + pad + ty::t_m().lh() + 6.0, ty::b_m().color(t::MUTED));
    cx.mark(name, col.x, y, col.w, h);
    cx.tap(col.x, y, col.w, h)
}

/// The history question: bring in the Kotlin app's backup, or start empty.
pub fn history(cx: &mut Ctx, f: &Form, notice: Option<&str>) -> (f32, Option<Act>) {
    let mut act = None;
    let mut col = Col::page(crate::train::TOP);
    meter(cx, &mut col, 1, "then your week and gear");
    col.para(cx.c, "Bring in your training from Avex?", ty::h_l(), 3);
    col.gap(gap::LINES);
    col.para(
        cx.c,
        "Pick the backup ZIP you made in Avex. Your workouts, program, body weight and photos come with it.",
        ty::b_l().color(t::MUTED),
        4,
    );
    col.gap(gap::SECTION);
    if card(cx, &mut col, "bring", "Bring it all in", "The coach starts from your history.", f.bring)
        && !f.importing
    {
        act = Some(Act::Bring(true));
    }
    col.gap(gap::GEAR);
    if card(cx, &mut col, "empty", "Start empty", "The first four workouts build a baseline.", !f.bring)
        && !f.importing
    {
        act = Some(Act::Bring(false));
    }
    col.gap(gap::SECTION);
    let words = match (f.importing, f.step) {
        (true, Some(s)) => s.words(),
        (true, None) => "Waiting for the file".into(),
        _ => "Continue".into(),
    };
    let (kh, tapped) = kit::light(cx, col.x, col.y, col.w, &words);
    cx.mark("continue", col.x, col.y, col.w, kh);
    col.take(kh);
    if tapped && !f.importing {
        act = Some(Act::Continue);
    }
    if let Some(n) = notice {
        col.gap(gap::LINES);
        col.para(cx.c, n, ty::b_s().color(t::accent()), 5);
    }
    (col.y + 24.0, act)
}

/// After the import: the drawing's figures from the store's report, its lines, and Continue,
/// which lands on Train. Returns whether Continue was tapped.
pub fn imported(cx: &mut Ctx, s: &crate::backup::Summary) -> (f32, bool) {
    let mut col = Col::page(crate::train::TOP);
    col.text(cx.c, &upper("Your history is in"), ty::lab_s());
    col.gap(gap::TITLE);
    col.para(cx.c, "Imported from Avex", ty::h_l(), 2);
    col.gap(gap::SECTION);
    col.text(cx.c, &upper("From the backup"), ty::lab_l());
    col.gap(gap::GEAR);
    let y = col.y;
    let third = col.w / 3.0;
    for (i, (label, n)) in [
        ("Workouts", s.workouts.to_string()),
        ("Sets", s.sets.to_string()),
        ("Records", s.records.to_string()),
    ]
    .iter()
    .enumerate()
    {
        let x = col.x + i as f32 * third;
        cx.c.text(&upper(label), x, y, ty::lab_m());
        cx.c.text(n, x, y + ty::lab_m().lh() + 6.0, ty::figure());
    }
    col.take(ty::lab_m().lh() + 6.0 + ty::figure().lh());
    col.gap(gap::LINES);
    let since = match &s.since {
        Some(m) => format!("{m} · {} lifted", s.volume),
        None => format!("{} lifted", s.volume),
    };
    col.text(cx.c, &upper(&since), ty::lab_m());
    for l in &s.lines {
        col.gap(gap::LINES);
        col.para(cx.c, l, ty::b_m().color(t::MUTED), 4);
    }
    col.gap(gap::SECTION);
    let (kh, tapped) = kit::light(cx, col.x, col.y, col.w, "Continue");
    cx.mark("continue", col.x, col.y, col.w, kh);
    col.take(kh);
    (col.y + 24.0, tapped)
}

pub fn page(cx: &mut Ctx, s: &today::Setup, f: &Form, notice: Option<&str>) -> (f32, Option<Act>) {
    let mut act = None;
    let mut col = Col::page(crate::train::TOP);
    meter(cx, &mut col, 2, "your week, then your gear");
    col.para(cx.c, "Which days do you train?", ty::h_l(), 2);
    col.gap(gap::LINES);
    col.para(
        cx.c,
        "Your plan is built round these days.",
        ty::b_l().color(t::MUTED),
        2,
    );

    // The week: seven round keys, Monday first.
    col.gap(gap::DAYS);
    let top = col.take(DAY_D);
    let step = (col.w - DAY_D) / 6.0;
    for (i, l) in LETTERS.iter().enumerate() {
        let x = col.x + i as f32 * step;
        let on = f.days[i];
        if on {
            cx.c.rect(x, top, DAY_D, DAY_D, DAY_D / 2.0, t::INK);
        } else {
            cx.c.outline(
                x,
                top,
                DAY_D,
                DAY_D,
                DAY_D / 2.0,
                t::HAIR,
                t::outline().mix(t::CAP, 0.35),
            );
        }
        let lt = ty::t_s()
            .color(if on { t::ground() } else { t::MUTED })
            .center();
        cx.c.text(l, x + DAY_D / 2.0, top + (DAY_D - lt.lh()) / 2.0, lt);
        // A 44-unit target round each.
        cx.mark(format!("day:{i}"), x - 2.0, top - 2.0, DAY_D + 4.0, DAY_D + 4.0);
        if cx.tap(x - 2.0, top - 2.0, DAY_D + 4.0, DAY_D + 4.0) && !f.building {
            act = Some(Act::Day(i));
        }
    }
    let n = f.days.iter().filter(|d| **d).count();
    col.gap(gap::GEAR);
    col.text(
        cx.c,
        &upper(&format!(
            "{n} day{} a week · {}",
            if n == 1 { "" } else { "s" },
            today::split_words(n)
        )),
        ty::lab_m(),
    );

    // The gear the plan may use.
    col.gap(gap::SECTION);
    col.text(cx.c, &upper("Your gear"), ty::lab_l());
    for (what, detail) in &s.gear {
        col.gap(gap::GEAR);
        col.text(cx.c, what, ty::t_m());
        col.gap(gap::GEAR_LINES);
        col.text(cx.c, detail, ty::b_m().size_to(13.0).color(t::MUTED));
    }
    col.gap(gap::GEAR);
    col.para(
        cx.c,
        "The plan only names weights you own.",
        ty::b_s().color(t::CAP),
        2,
    );

    // The one key.
    col.gap(gap::SECTION);
    let words = if f.building {
        "Building your plan"
    } else {
        "Build my plan"
    };
    let (kh, tapped) = kit::light(cx, col.x, col.y, col.w, words);
    cx.mark("build", col.x, col.y, col.w, kh);
    col.take(kh);
    if tapped && !f.building && n > 0 {
        act = Some(Act::Build);
    }
    if let Some(n) = notice {
        col.gap(gap::LINES);
        col.para(cx.c, n, ty::b_s().color(t::accent()), 3);
    }
    (col.y + 24.0, act)
}

/// The store did not open: what happened and where, in plain words. Nothing to tap.
pub fn unopened(cx: &mut Ctx, why: &str) -> f32 {
    let mut col = Col::page(crate::train::TOP);
    col.text(cx.c, &upper("Avex RS"), ty::lab_s());
    col.gap(gap::TITLE);
    col.para(cx.c, "Your training could not be opened.", ty::h_m(), 3);
    col.gap(gap::LINES);
    col.para(cx.c, why, ty::b_m().color(t::MUTED), 8);
    col.y
}

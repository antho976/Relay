//! The morning check-in (Relay design 48, "train--checkin"; Kotlin `CheckinSheet`): sleep,
//! soreness, stress and drive as four sliders that drag by touch and move by keys, "Feeling
//! unwell", an optional weight, the line saying what the answers do to today, Later and Save. The
//! line is the store's (`Avex::checkin_preview`), asked of the worker as the sliders move.

use relay_gym::avex::CheckinInput;

use crate::draw::WIDTH;
use crate::kit::{self, Ctx};
use crate::store::Cmd;
use crate::theme::{self as t, ty, upper};

/// Kotlin `CheckinQuestion`: each question's words and its five answers.
pub const QUESTIONS: [(&str, &str, &str, [&str; 5]); 4] = [
    ("Sleep", "Rough", "Great", ["Rough", "Poor", "OK", "Good", "Great"]),
    ("Soreness", "None", "Very", ["None", "A bit", "Some", "Sore", "Very"]),
    ("Stress", "Calm", "Very", ["Calm", "Low", "Some", "High", "Very"]),
    ("Drive", "Flat", "Eager", ["Flat", "Low", "OK", "Keen", "Eager"]),
];

/// The lightest and heaviest weigh-in taken (Kotlin's `MIN_BODYWEIGHT_LB`, `MAX_BODYWEIGHT_LB`).
pub const WEIGHT_LB: (f64, f64) = (50.0, 700.0);

/// The sheet while it is open.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Sheet {
    /// Sleep, soreness, stress, drive: 1 to 5, or not answered.
    pub answers: [Option<i32>; 4],
    pub sick: bool,
    /// The weight as typed.
    pub weight: String,
    /// The answers' number: a preview for older answers is dropped.
    pub n: u64,
    /// The store's line for answers `n` (empty until it comes).
    pub line: String,
    /// The slider the keys move.
    pub focus: usize,
    /// A weight that is not one, in words.
    pub error: Option<String>,
}

impl Sheet {
    /// Opened with today's check-in, if there is one.
    pub fn new(today: Option<&CheckinInput>) -> Sheet {
        let mut s = Sheet::default();
        if let Some(c) = today {
            s.answers = [c.sleep_quality, c.soreness, c.stress, c.motivation];
            s.sick = c.sick;
        }
        s
    }

    pub fn input(&self) -> CheckinInput {
        CheckinInput {
            sleep_quality: self.answers[0],
            soreness: self.answers[1],
            stress: self.answers[2],
            motivation: self.answers[3],
            sick: self.sick,
            ..Default::default()
        }
    }

    /// The answers changed: number them and ask the worker what they do to today.
    pub fn changed(&mut self) -> Cmd {
        self.n += 1;
        Cmd::Preview(self.n, self.input())
    }

    /// The keys: up and down pick the slider, left and right move it one answer.
    pub fn key(&mut self, dx: i32, dy: i32) -> Option<Cmd> {
        if dy != 0 {
            self.focus = (self.focus as i32 + dy).clamp(0, 3) as usize;
        }
        if dx == 0 {
            return None;
        }
        let v = self.answers[self.focus].unwrap_or(3);
        let nv = if self.answers[self.focus].is_none() { 3 } else { (v + dx).clamp(1, 5) };
        self.answers[self.focus] = Some(nv);
        Some(self.changed())
    }

    /// The weight typed, if it is one: `Ok(None)` when empty.
    pub fn weight_lb(&self) -> Result<Option<f64>, String> {
        let w = self.weight.trim();
        if w.is_empty() {
            return Ok(None);
        }
        match w.parse::<f64>() {
            Ok(v) if (WEIGHT_LB.0..=WEIGHT_LB.1).contains(&v) => Ok(Some(v)),
            _ => Err(format!("Enter {}–{} lb.", WEIGHT_LB.0, WEIGHT_LB.1)),
        }
    }
}

/// What the sheet asked for.
#[derive(Clone, Debug)]
pub enum Act {
    Later,
    Save,
    /// The answers moved: ask for the line.
    Ask(Cmd),
}

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;
/// A slider's thumb radius and its touch band's half-height.
const THUMB: f32 = 9.0;
const BAND: f32 = 22.0;

/// The sheet over Train. Returns what was asked.
pub fn sheet(cx: &mut Ctx, s: &mut Sheet, bottom: f32) -> Option<Act> {
    let title = ty::h_l();
    let sub = ty::lab_m();
    let q = ty::t_m().size_to(17.0);
    // The sheet's height as it is laid out below.
    let h = 32.0 + title.lh() + 6.0 + sub.lh() + 20.0 + 4.0 * (q.lh() + 22.0 + 20.0 + sub.lh() + 22.0) + 60.0 + 40.0 + 24.0
        + ty::t_m().size_to(16.0).lh() + 20.0 + 52.0 + 28.0;
    let top = crate::workout::sheet_frame(cx, h, bottom, 1.0);
    let mut act = None;
    cx.c.rect(WIDTH / 2.0 - 18.0, top + 10.0, 36.0, 4.0, 2.0, t::outline());
    let mut y = top + 32.0;
    cx.c.text("Today's check-in", X, y, title);
    y += title.lh() + 6.0;
    cx.c.text(&upper("Answer what you know, skip the rest"), X, y, sub);
    y += sub.lh() + 20.0;
    for (i, (name, low, high, words)) in QUESTIONS.iter().enumerate() {
        let v = s.answers[i];
        let word = v.map_or("Not set", |v| words[(v - 1) as usize]);
        let focused = s.focus == i;
        cx.c.text(name, X, y, q.color(if focused { t::INK } else { t::NAME_QUIET }));
        cx.c.text(&upper(word), X + W, y + (q.lh() - sub.lh()) / 2.0, sub.right().color(if v.is_some() { t::MUTED } else { t::DIM }));
        y += q.lh() + 22.0;
        // The track, filled to the thumb.
        let ty0 = y;
        cx.c.rect(X, ty0 - 1.0, W, 2.0, 1.0, t::track());
        if let Some(v) = v {
            let tx = X + W * (v - 1) as f32 / 4.0;
            cx.c.rect(X, ty0 - 1.0, tx - X, 2.0, 1.0, t::accent());
            cx.c.circle(tx, ty0, THUMB + 2.0, t::accent());
            cx.c.circle(tx, ty0, THUMB - 0.5, t::INK);
        }
        let band = [X - 12.0, ty0 - BAND, W + 24.0, 2.0 * BAND];
        cx.mark(format!("slider:{i}"), band[0], band[1], band[2], band[3]);
        let at = |px: f32| (((px - X) / W * 4.0).round() as i32 + 1).clamp(1, 5);
        let mut nv = None;
        if cx.ui.swiping_in(band[0], band[1], band[2], band[3])
            && let Some((px, _)) = cx.ui.finger()
        {
            nv = Some(at(px));
        }
        if let Some((px, _)) = cx.ui.tap_here()
            && cx.tap(band[0], band[1], band[2], band[3])
        {
            nv = Some(at(px));
        }
        if let Some(n) = nv {
            s.focus = i;
            if s.answers[i] != Some(n) {
                s.answers[i] = Some(n);
                act = Some(Act::Ask(s.changed()));
            }
        }
        y += 20.0;
        cx.c.text(&upper(low), X, y, sub);
        cx.c.text(&upper(high), X + W, y, sub.right());
        y += sub.lh() + 22.0;
    }
    // Feeling unwell.
    let ts = ty::t_m().size_to(17.0);
    cx.c.text("Feeling unwell", X, y, ts);
    cx.c.text(&upper("Nothing is pushed until it passes"), X, y + ts.lh() + 4.0, sub);
    let (sw, sh) = (42.0, 24.0);
    let sx = X + W - sw;
    let sy = y + (ts.lh() + 4.0 + sub.lh() - sh) / 2.0;
    cx.c.rect(sx, sy, sw, sh, sh / 2.0, if s.sick { t::accent() } else { t::tile2() });
    cx.c.circle(if s.sick { sx + sw - sh / 2.0 } else { sx + sh / 2.0 }, sy + sh / 2.0, 9.0, if s.sick { t::INK } else { t::MUTED });
    let row = [X, y - 8.0, W, ts.lh() + 4.0 + sub.lh() + 16.0];
    cx.mark("unwell", row[0], row[1], row[2], row[3]);
    if cx.tap(row[0], row[1], row[2], row[3]) {
        s.sick = !s.sick;
        act = Some(Act::Ask(s.changed()));
    }
    y += 60.0;
    // The weight.
    let fh = 40.0;
    let fw = 132.0;
    cx.c.text("Weight", X, y + (fh - ts.lh()) / 2.0, ts);
    let fx = X + W - fw;
    let editing = cx.focus.is("weight");
    if editing {
        s.weight = cx.focus.text.clone();
    }
    cx.c.outline(fx, y, fw, fh, t::KEY_R, t::HAIR, if editing { t::accent() } else { t::outline().mix(t::CAP, 0.35) });
    let vs = ty::b_l().size_to(16.0);
    if s.weight.is_empty() && !editing {
        cx.c.text("Optional", fx + 12.0, y + (fh - vs.lh()) / 2.0, vs.color(t::DIM));
    } else {
        cx.c.text(&s.weight, fx + 12.0, y + (fh - vs.lh()) / 2.0, vs);
    }
    if editing {
        let before = s.weight.clone();
        kit::caret(cx, &before, fx + 12.0, y + (fh - vs.lh()) / 2.0, vs.lh(), vs);
    }
    cx.c.text("LB", fx + fw - 12.0, y + (fh - sub.lh()) / 2.0, sub.right());
    cx.mark("weight", fx, y, fw, fh);
    kit::field(cx, "weight", [fx, y, fw, fh], &s.weight.clone(), kit::Kb::Text);
    if cx.focus.entered("weight") {
        cx.focus.blur();
    }
    y += fh + 24.0;
    // What it does to today, from the store.
    let ls = ty::t_m().size_to(16.0).color(t::INK);
    match &s.error {
        Some(e) => {
            cx.c.text(e, X, y, ls.color(t::accent()));
        }
        None => {
            cx.c.circle(X + 5.0, y + ls.lh() / 2.0, 4.5, t::accent());
            let line = if s.line.is_empty() { "Today: reading…" } else { s.line.as_str() };
            cx.c.text(line, X + 18.0, y, ls);
        }
    }
    y += ls.lh() + 20.0;
    // Later and Save: the sheet's single commit takes the accent.
    let bh = 52.0;
    let lw = 78.0;
    cx.c.outline(X, y, lw, bh, t::KEY_R, t::HAIR, t::outline().mix(t::CAP, 0.35));
    let ks = ty::t_m().semi().center();
    cx.c.text("Later", X + lw / 2.0, y + (bh - ks.lh()) / 2.0, ks);
    cx.mark("later", X, y, lw, bh);
    if cx.tap(X, y, lw, bh) {
        act = Some(Act::Later);
    }
    let sx = X + lw + 10.0;
    let sw = W - lw - 10.0;
    cx.c.rect(sx, y, sw, bh, t::KEY_R, if cx.pressed(sx, y, sw, bh) { t::accent().mix(t::ground(), 0.15) } else { t::accent() });
    cx.c.text("Save", sx + sw / 2.0, y + (bh - ks.lh()) / 2.0, ks.color(t::on_accent()));
    cx.mark("save", sx, y, sw, bh);
    if cx.tap(sx, y, sw, bh) {
        act = Some(Act::Save);
    }
    if act.is_none() && crate::workout::outside(cx, [0.0, top, WIDTH, 3000.0]) {
        act = Some(Act::Later);
    }
    cx.ui.layer = crate::ui::layer::CONTENT;
    act
}

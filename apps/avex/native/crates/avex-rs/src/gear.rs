//! The Gear page (RS_SPEC 2; Relay design 48, "profile--gear", redrawn with design 52's heat):
//! what you own first, the dumbbell pairs on a drawn rack (the sizes sold between them as empty
//! slots, so the gaps read) and the stack as a row of plates, each set in place (a pair added, the
//! plates counted); then what the coach advises next, its lifts' readings, "Bought them" in red and
//! "Not now". Opened from Profile, Train's advice row, the Coach page or Settings; Back returns
//! there. Every write goes through the store (`add_dumbbells`, `set_stack_plates`, `gear_bought`,
//! `quiet_gear_advice`).

use crate::draw::{Rgba, WIDTH};
use crate::kit::{self, Ctx};
use crate::open;
use crate::store::Cmd;
use crate::theme::{self as t, ty, upper};
use crate::today::{CoachData, MONTHS, date_of};
use relay_gym::gear::{Gear, LOAD_EPS_LB};
use relay_gym::units::trim_decimal;

#[derive(Default, Debug)]
pub struct Local {
    pub scroll: crate::ui::Scroll,
    /// The page it was opened over (Back returns there while it is still open), `None` the tabs.
    pub from: Option<crate::app::Page>,
    /// A typed value the store would not take, in words.
    pub error: Option<String>,
    /// The owned pair tapped on the rack (its weight): its row, with Remove, shows under the rack.
    pub picked: Option<f64>,
}

#[derive(Default, Debug)]
pub struct Out {
    pub back: bool,
    pub cmds: Vec<Cmd>,
    /// "When to buy heavier" was tapped: the lesson to open.
    pub lesson: Option<String>,
    /// "Remove" on a picked pair: its weight (the app says it, with Undo).
    pub removed: Option<f64>,
}

// ── Words and the rack ───────────────────────────────────────────────────────

/// A place on the rack.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Slot {
    pub lb: f64,
    pub state: SlotState,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SlotState {
    /// A pair you own.
    Owned,
    /// A size sold between the ones you own, not owned.
    Missing,
    /// The size the coach advises buying.
    Advised,
}

/// The most places the rack draws before it keeps only what is owned and advised.
pub const RACK_MAX: usize = 12;

/// The rack, lightest first: every size sold from 5 lb (or the lightest owned) to the heaviest
/// owned or advised, each owned, missing or advised; the owned odd sizes (12.5) in their place. Past
/// [`RACK_MAX`] places the missing ones drop out. With nothing owned, 5 to 25 lb, all missing.
pub fn rack(gear: &Gear, advised: Option<f64>) -> Vec<Slot> {
    let owned = gear.dumbbells();
    let sold = relay_gym::coach::GearThresholds::default().sizes_lb;
    let has = |v: &[f64], lb: f64| v.iter().any(|w| (w - lb).abs() < LOAD_EPS_LB);
    let mut top = owned.iter().copied().chain(advised).fold(0.0, f64::max);
    if top <= 0.0 {
        top = 25.0;
    }
    let bottom = owned.first().copied().unwrap_or(5.0).min(5.0);
    let mut lbs: Vec<f64> = sold.iter().copied().filter(|s| *s >= bottom - LOAD_EPS_LB && *s <= top + LOAD_EPS_LB).collect();
    for w in owned.iter().copied().chain(advised) {
        if !has(&lbs, w) {
            lbs.push(w);
        }
    }
    lbs.sort_by(f64::total_cmp);
    let state = |lb: f64| {
        if advised.is_some_and(|a| (a - lb).abs() < LOAD_EPS_LB) && !has(&owned, lb) {
            SlotState::Advised
        } else if has(&owned, lb) {
            SlotState::Owned
        } else {
            SlotState::Missing
        }
    };
    let mut v: Vec<Slot> = lbs.into_iter().map(|lb| Slot { lb, state: state(lb) }).collect();
    if v.len() > RACK_MAX {
        v.retain(|s| s.state != SlotState::Missing);
    }
    v
}

/// The line under the title: "2 pairs, 10 to 20 lb · 16 plates of 15 lb".
pub fn summary(gear: &Gear) -> String {
    let p = gear.dumbbells();
    let pairs = match p.as_slice() {
        [] => "No pairs yet".to_string(),
        [one] => format!("1 pair, {} lb", trim_decimal(*one)),
        [lo, .., hi] => format!("{} pairs, {} to {} lb", p.len(), trim_decimal(*lo), trim_decimal(*hi)),
    };
    let stack = match gear.stack_plates {
        Some(n) => format!("{n} plate{} of {} lb", if n == 1 { "" } else { "s" }, trim_decimal(gear.plate_lb)),
        None => "stack not counted".into(),
    };
    format!("{pairs} · {stack}")
}

/// What the advice section leads with when there is none: (headline, why).
pub fn no_advice(quiet_until: Option<i64>, tz: &jiff::tz::TimeZone) -> (String, String) {
    match quiet_until {
        Some(q) => {
            let at = date_of(q, tz);
            ("Not now".into(), format!("You said not now. The coach looks again on {} {}.", at.day(), MONTHS[at.month() as usize - 1]))
        }
        None => ("Nothing to buy".into(), "Every lift still has room at the weights you own.".into()),
    }
}

// ── The page ─────────────────────────────────────────────────────────────────

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;

/// "Pair" and "Plates" fields' ids.
pub const PAIR_FIELD: &str = "pair";
pub const PLATES_FIELD: &str = "plates";

/// The advice's lesson, "When to buy heavier", as a link in the accent. Returns its height.
fn lesson_link(cx: &mut Ctx, y: f32, out: &mut Out) -> f32 {
    let Some(l) = relay_gym::academy::lesson(relay_gym::academy::GEAR_BUY) else { return 0.0 };
    let ls = ty::lab_m().size_to(12.0).color(t::accent());
    let w = crate::academy::link(cx.c, l.title, X, y, W, ls, false);
    cx.mark("lesson:buy-heavier", X, y - 12.0, w, ls.lh() + 24.0);
    if cx.tap(X, y - 12.0, w, ls.lh() + 24.0) {
        out.lesson = Some(l.id.to_string());
    }
    ls.lh()
}

/// A section's heading with a label at its right. Returns its height.
fn heading(cx: &mut Ctx, y: f32, left: &str, right: &str, rc: Rgba) -> f32 {
    let hl = ty::lab_l().size_to(14.0).color(t::INK);
    let lab = ty::lab_m().size_to(12.0);
    cx.c.text(&upper(left), X, y, hl);
    if !right.is_empty() {
        cx.c.text(&upper(right), X + W, y + (hl.lh() - lab.lh()) / 2.0, lab.right().color(rc));
    }
    hl.lh()
}

/// Draw the page; returns its height.
pub fn page(cx: &mut Ctx, d: &CoachData, l: &mut Local, tz: &jiff::tz::TimeZone, out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    y += open::BAR_H + 30.0;
    let ts = open::ty::title().size_to(42.0);
    cx.c.text("Gear", X, y, ts);
    y += ts.lh() + 8.0;
    let lab = ty::lab_m();
    cx.c.text(&upper(&summary(&d.gear)), X, y, lab);
    y += lab.lh() + 34.0;

    y = dumbbells(cx, d, l, y, out);
    y += 36.0;
    y = stack(cx, d, l, y, out);
    if let Some(e) = &l.error {
        y += 12.0;
        y += cx.c.para(e, X, y, W, ty::b_m().color(t::accent()), 2);
    }
    y += 40.0;
    advice(cx, d, y, tz, out)
}

/// The rack, its figures under it, and "Add a pair" in place under them. Returns the bottom.
fn dumbbells(cx: &mut Ctx, d: &CoachData, l: &mut Local, mut y: f32, out: &mut Out) -> f32 {
    let owned = d.gear.dumbbells().len();
    let right = match owned { 0 => String::new(), 1 => "1 pair · lb".into(), n => format!("{n} pairs · lb") };
    y += heading(cx, y, "Dumbbells", &right, t::CAP) + 14.0;
    let slots = rack(&d.gear, d.advice.as_ref().and_then(|a| a.size_lb));
    let n = slots.len().max(1);
    let sw = W / n as f32;
    let (lo, hi) = slots.iter().fold((f64::MAX, f64::MIN), |(a, b), s| (a.min(s.lb), b.max(s.lb)));
    let tag_room = if slots.iter().any(|s| s.state == SlotState::Advised) { kit::tag_h() + 8.0 } else { 0.0 };
    let max_head = 34.0;
    let rail = y + tag_room + max_head + 3.0;
    cx.c.rect(X, rail, W, 2.0, 1.0, t::track());
    let fig = ty::h_s().size_to(if n > 8 { 16.0 } else { 19.0 });
    for (i, s) in slots.iter().enumerate() {
        let mx = X + sw * (i as f32 + 0.5);
        let f = if hi > lo { ((s.lb - lo) / (hi - lo)) as f32 } else { 1.0 };
        let hh = 14.0 + (max_head - 14.0) * f;
        let gw = (sw - 8.0).min(46.0);
        bell(cx, mx, rail - 1.0, gw, hh, s.state);
        let c = match s.state { SlotState::Owned => t::INK, SlotState::Missing => t::CAP, SlotState::Advised => t::accent() };
        cx.c.text(&trim_decimal(s.lb), mx, rail + 10.0, fig.color(c).center());
        // An owned pair is a tap: it picks the pair (again: lets it go), and the picked one is
        // underlined in ink.
        if s.state == SlotState::Owned {
            let on = l.picked.is_some_and(|p| (p - s.lb).abs() < 0.01);
            if on {
                cx.c.rect(mx - 9.0, rail + 12.0 + fig.lh(), 18.0, 2.0, 1.0, t::INK);
            }
            let hit = [mx - sw / 2.0, rail - max_head - 6.0, sw, max_head + 6.0 + 12.0 + fig.lh() + 6.0];
            cx.mark(format!("pair:{}", trim_decimal(s.lb)), hit[0], hit[1], hit[2], hit[3]);
            if cx.tap(hit[0], hit[1], hit[2], hit[3]) {
                l.picked = if on { None } else { Some(s.lb) };
                cx.focus.blur();
            }
        }
        if s.state == SlotState::Advised {
            let tw = kit::tag_w(cx.c, "Next");
            let tx = (mx - tw / 2.0).clamp(X, X + W - tw);
            kit::tag(cx.c, tx, rail - 1.0 - hh - 8.0 - kit::tag_h(), "Next");
        }
    }
    y = rail + 10.0 + fig.lh();
    if owned == 0 {
        y += 10.0;
        y += cx.c.para("No pairs yet. Add the ones you own and the coach plans your dumbbell lifts with them.", X, y, W, ty::b_m().color(t::MUTED), 2);
    }
    // The pair picked on the rack: its words and Remove (said with Undo, so it asks nothing).
    l.picked = l.picked.filter(|p| d.gear.dumbbells().iter().any(|w| (w - p).abs() < 0.01));
    if let Some(lb) = l.picked {
        y += 18.0;
        let (ns, key) = (ty::t_m().size_to(16.0), ty::t_s().size_to(14.0));
        let kh = key.lh() + 14.0;
        cx.c.text(&format!("{} lb pair", trim_decimal(lb)), X, y + (kh - ns.lh()) / 2.0, ns);
        let ((kw, _), tapped) = kit::pill(cx, X + W, y, "Remove", key);
        cx.mark("pair-remove", X + W - kw, y - 6.0, kw, kh + 12.0);
        if tapped {
            out.removed = Some(lb);
            l.picked = None;
        }
        y += kh;
    }
    // One more pair, typed in place.
    y += 16.0;
    let row_h = 44.0;
    let editing = cx.focus.is(PAIR_FIELD);
    let ls = ty::lab_m().size_to(12.0);
    if editing {
        let fs = ty::h_s().size_to(24.0);
        let text = cx.focus.text.clone();
        let ty0 = y + (row_h - fs.lh()) / 2.0;
        let w = cx.c.text(&text, X, ty0, fs);
        kit::caret(cx, "", X + w, ty0, fs.lh(), fs);
        let us = ty::b_m().color(t::MUTED);
        cx.c.text("lb", X + w + 10.0, ty0 + cx.c.baseline(fs) - cx.c.baseline(us), us);
        cx.c.text(&upper("Enter adds it"), X + W, y + (row_h - ls.lh()) / 2.0, ls.right().color(t::accent()));
        cx.c.rect(X, y + row_h - 1.0, W, 1.0, 0.0, t::accent());
    } else {
        let (px, py) = (X + 6.0, y + row_h / 2.0);
        cx.c.rect(px - 6.0, py - 0.9, 12.0, 1.8, 0.9, t::accent());
        cx.c.rect(px - 0.9, py - 6.0, 1.8, 12.0, 0.9, t::accent());
        cx.c.text(&upper("Add a pair"), X + 22.0, y + (row_h - ls.lh()) / 2.0, ls.color(t::accent()));
        if owned > 0 && l.picked.is_none() {
            cx.c.text(&upper("Tap a pair to remove it"), X + W, y + (row_h - ls.lh()) / 2.0, ty::lab_s().right());
        }
    }
    cx.mark("add-pair", X, y, W, row_h);
    kit::field(cx, PAIR_FIELD, [X, y, W, row_h], "", kit::Kb::Text);
    if cx.focus.entered(PAIR_FIELD) {
        match cx.focus.text.trim().parse::<f64>() {
            Ok(lb) if lb > 0.0 && lb <= 200.0 => {
                out.cmds.push(Cmd::AddPair(lb));
                l.error = None;
            }
            _ => l.error = Some("A pair's weight is a number of pounds, 1 to 200.".into()),
        }
        cx.focus.blur();
    }
    y + row_h
}

/// One pair lying on the rail, centred at `mx`: two heads `hh` tall joined by the handle. Owned is
/// filled red; missing an outline; advised a red outline.
fn bell(cx: &mut Ctx, mx: f32, base: f32, gw: f32, hh: f32, s: SlotState) {
    let hw = (gw * 0.3).max(5.0);
    let (lx, rx) = (mx - gw / 2.0, mx + gw / 2.0 - hw);
    let top = base - hh;
    let handle_y = base - hh / 2.0 - 1.25;
    match s {
        SlotState::Owned => {
            cx.c.rect(lx + hw, handle_y, gw - 2.0 * hw, 2.5, 1.0, t::accent().mix(t::ground(), 0.25));
            cx.c.rect(lx, top, hw, hh, 2.0, t::accent());
            cx.c.rect(rx, top, hw, hh, 2.0, t::accent());
        }
        SlotState::Missing | SlotState::Advised => {
            let c = if s == SlotState::Advised { t::accent() } else { t::outline().mix(t::CAP, 0.2) };
            let wgt = if s == SlotState::Advised { 1.5 } else { t::HAIR };
            cx.c.rect(lx + hw, handle_y + 0.5, gw - 2.0 * hw, 1.5, 0.5, c);
            cx.c.outline(lx, top, hw, hh, 2.0, wgt, c);
            cx.c.outline(rx, top, hw, hh, 2.0, wgt, c);
        }
    }
}

/// The stack: its top weight in serif, the plates as a row, the machine's other parts in a line;
/// the count set by a tap. Returns the bottom.
fn stack(cx: &mut Ctx, d: &CoachData, l: &mut Local, mut y: f32, out: &mut Out) -> f32 {
    y += heading(cx, y, "Stack", "MWM-989", t::CAP) + 14.0;
    let top = y;
    let plate = d.gear.plate_lb;
    let editing = cx.focus.is(PLATES_FIELD);
    let fs = ty::h_m();
    let us = ty::b_m().color(t::MUTED);
    let ls = ty::lab_m().size_to(12.0);
    let shown: Option<u32> = if editing { cx.focus.text.trim().parse().ok() } else { d.gear.stack_plates };
    if editing {
        let text = cx.focus.text.clone();
        let w = cx.c.text(&text, X, y, fs);
        kit::caret(cx, "", X + w, y, fs.lh(), fs);
        cx.c.text(&format!("plates of {} lb", trim_decimal(plate)), X + w + 10.0, y + cx.c.baseline(fs) - cx.c.baseline(us), us);
        cx.c.text(&upper("1 to 40, then Enter"), X + W, y + (fs.lh() - ls.lh()) / 2.0, ls.right().color(t::accent()));
    } else if let Some(n) = d.gear.stack_plates {
        let w = cx.c.text(&trim_decimal(n as f64 * plate), X, y, fs);
        cx.c.text("lb at the top", X + w + 8.0, y + cx.c.baseline(fs) - cx.c.baseline(us), us);
        cx.c.text(&upper(&format!("{n} × {} lb", trim_decimal(plate))), X + W, y + (fs.lh() - ls.lh()) / 2.0, ls.right());
    } else {
        cx.c.text("How many plates?", X, y, fs.color(t::CAP));
        cx.c.text(&upper(&format!("{} lb each", trim_decimal(plate))), X + W, y + (fs.lh() - ls.lh()) / 2.0, ls.right());
    }
    y += fs.lh() + 12.0;
    // The plates, one cell each, in ink (the rack above holds the page's red); uncounted, a dozen
    // empty ones.
    let cells: Vec<Rgba> = match shown {
        Some(n) if n > 0 => vec![t::MUTED; n.min(40) as usize],
        _ => vec![t::track(); 12],
    };
    let gap = if cells.len() > 24 { 2.0 } else { 3.0 };
    let cw = (W - gap * (cells.len() as f32 - 1.0)) / cells.len() as f32;
    for (i, c) in cells.iter().enumerate() {
        cx.c.rect(X + i as f32 * (cw + gap), y, cw, 12.0, 2.0, *c);
    }
    y += 12.0;
    if d.gear.stack_plates.is_none() && !editing {
        y += 12.0;
        y += cx.c.para("Tap to count them. The coach plans stack lifts by the plate.", X, y, W, ty::b_m().color(t::MUTED), 2);
    }
    cx.mark("stack", X, top - 8.0, W, y - top + 16.0);
    let now = d.gear.stack_plates.map(|n| n.to_string()).unwrap_or_default();
    kit::field(cx, PLATES_FIELD, [X, top - 8.0, W, y - top + 16.0], &now, kit::Kb::Number);
    if cx.focus.entered(PLATES_FIELD) {
        let t = cx.focus.text.trim().to_string();
        match t.parse::<u32>() {
            _ if t.is_empty() => out.cmds.push(Cmd::StackPlates(None)),
            Ok(n) if (1..=40).contains(&n) => {
                out.cmds.push(Cmd::StackPlates(Some(n)));
                l.error = None;
            }
            _ => l.error = Some("The stack holds 1 to 40 plates.".into()),
        }
        cx.focus.blur();
    }
    y += 14.0;
    y += cx.c.para("Flat bench · high and low pulleys", X, y, W, ty::b_m().color(t::MUTED), 1);
    y
}

/// What the coach advises: the headline, why, each lift's reading, the lesson, the keys. Returns
/// the page's height.
fn advice(cx: &mut Ctx, d: &CoachData, mut y: f32, tz: &jiff::tz::TimeZone, out: &mut Out) -> f32 {
    let lab = ty::lab_m();
    let from_pass = d.advice_change.is_some();
    let right = match (&d.advice, from_pass) { (None, _) => "", (_, true) => "From Monday's pass", _ => "Read today" };
    y += heading(cx, y, "Coach advice", right, if from_pass { t::accent() } else { t::CAP }) + 16.0;
    let Some(a) = &d.advice else {
        let (head, why) = no_advice(d.quiet_until, tz);
        y += cx.c.para(&head, X, y, W, ty::h_m().color(t::CAP), 1) + 8.0;
        y += cx.c.para(&why, X, y, W, ty::b_m().size_to(15.0).color(t::MUTED), 3) + 16.0;
        y += lesson_link(cx, y, out);
        return y + 40.0;
    };
    let (head, line) = crate::coach::advice_words(a);
    y += cx.c.para(&head, X, y, W, ty::h_l().size_to(32.0), 2) + 10.0;
    if !line.is_empty() {
        y += cx.c.para(&line, X, y, W, ty::b_m().size_to(15.0).color(t::MUTED), 3) + 18.0;
    }
    let size = a.size_lb.map(trim_decimal);
    // At most four lifts as rows; the rest by name (no long run of alike rows).
    let shown = a.lifts.len().min(if a.lifts.len() > 4 { 3 } else { 4 });
    for (name, at, reps, pred) in a.lifts.iter().take(shown) {
        let y0 = y;
        let ns = ty::t_m().size_to(16.0);
        cx.c.text_fit(name, X, y0, W * 0.6, ns);
        let at_words = if a.size_lb.is_some() { format!("{} lb", trim_decimal(*at)) } else { format!("{} plates", trim_decimal(*at / d.gear.plate_lb)) };
        cx.c.text(&upper(&format!("{at_words} · could do {reps}")), X, y0 + ns.lh() + 2.0, lab);
        if let (Some(p), Some(sz)) = (pred, &size) {
            let ats = upper(&format!("at {sz}"));
            let aw = cx.c.measure(&ats, lab);
            cx.c.text(&ats, X + W, y0 + 12.0, lab.right());
            let ps = ty::h_s().size_to(22.0).right();
            cx.c.text(&format!("{p} reps"), X + W - aw - 14.0, y0 + 4.0, ps);
        }
        y += ns.lh() + 2.0 + lab.lh() + 16.0;
    }
    if a.lifts.len() > shown {
        let rest: Vec<&str> = a.lifts[shown..].iter().map(|l| l.0.as_str()).collect();
        y += cx.c.para(&format!("And {} more: {}.", rest.len(), rest.join(", ")), X, y, W, ty::b_m().size_to(14.0).color(t::MUTED), 3) + 12.0;
    }
    if !a.unchanged.is_empty() {
        let names = a.unchanged.join(", ");
        y += cx.c.para(&format!("{names} would not change."), X, y, W, ty::b_m().size_to(14.0).color(t::MUTED), 3) + 16.0;
    }
    y += lesson_link(cx, y, out) + 20.0;
    // Bought them (when there is a pair to buy), the page's one red key, and Not now.
    let nw = 140.0;
    let mut kh = 0.0;
    if let Some(lb) = a.size_lb {
        let (h, tapped) = kit::light(cx, X, y, W - nw - 14.0, "Bought them");
        kh = h;
        cx.mark("bought", X, y, W - nw - 14.0, h);
        if tapped {
            out.cmds.push(Cmd::GearBought(d.advice_change, Some(lb)));
        }
    }
    let (h, tapped) = kit::outlined(cx, X + W - nw, y, nw, "Not now");
    cx.mark("not-now", X + W - nw, y, nw, h);
    if tapped {
        out.cmds.push(Cmd::GearNotNow);
    }
    y + h.max(kh) + 40.0
}

#[cfg(test)]
mod one_plate {
    #[test]
    fn a_stack_of_one_reads_in_the_singular() {
        let g = |n| super::summary(&relay_gym::gear::Gear { dumbbells_lb: vec![10.0], plate_lb: 15.0, stack_plates: Some(n) });
        assert_eq!(g(1), "1 pair, 10 lb · 1 plate of 15 lb");
        assert_eq!(g(16), "1 pair, 10 lb · 16 plates of 15 lb");
    }
}
